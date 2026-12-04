/*
** R-Type
** File description:
** test_render
*/

#include "RenderSystem.hpp"
#include "Engine.hpp"
#include "TestUtils.hpp"
#include <map>
#include <tuple>
#include <vector>

// Headless renderer: records what the RenderSystem asks for, opens no window.
class FakeRenderer : public IRenderer {
public:
    bool open = true;
    int begins = 0;
    int ends = 0;
    std::vector<std::string> loaded;                 // real loads (cache misses)
    std::map<std::string, uint32_t> cache;           // like a real renderer: one load per path, failures included
    std::string order;                               // 's' / 't' / 'r' in drawing order
    std::vector<std::tuple<std::string, float, float>> texts;   // (text, x, scaleY) of every drawn text
    std::vector<std::pair<float, float>> scales;     // (scaleX, scaleY) of every drawn sprite
    std::vector<std::pair<uint32_t, float>> drawn;   // (texture, x) in drawing order
    std::vector<std::pair<float, float>> rects;      // (width * scaleX, x) of every drawn rect

    bool isOpen() const override { return open; }
    uint32_t loadTexture(const std::string& path) override {
        auto it = cache.find(path);
        if (it != cache.end())
            return it->second;
        loaded.push_back(path);
        uint32_t id = path == "missing.png" ? 0 : static_cast<uint32_t>(loaded.size());
        cache[path] = id;
        return id;
    }
    void beginFrame() override { ++begins; }
    void drawSprite(const Sprite& sprite, float x, float, float sx, float sy) override {
        order += 's';
        drawn.push_back({sprite.texture, x});
        scales.push_back({sx, sy});
    }
    void drawText(const Text& text, const Transform2D& t) override {
        order += 't';
        texts.push_back({text.text, t.x, t.scaleY});
    }
    void drawRect(const Rect& rect, const Transform2D& t) override {
        order += 'r';
        rects.push_back({rect.width * t.scaleX, t.x});
    }
    void endFrame() override { ++ends; }
};

static const Clock::Duration kDt{1.0f / 60.0f};

static EntityHandle spawn(Registry& r, const std::string& url, float x, int layer = 0)
{
    EntityHandle h = r.createEntity();
    auto sprite = std::make_unique<Sprite>(url);

    sprite->layer = layer;
    r.addComponent(h, std::move(sprite));
    r.addComponent(h, std::make_unique<Transform2D>(x, 0));
    return h;
}

static void testDrawsInLayerOrder()
{
    Registry r;
    FakeRenderer f;
    RenderSystem s(f);

    spawn(r, "front.png", 1, 5);
    spawn(r, "back-a.png", 2, 0);
    spawn(r, "back-b.png", 3, 0);
    s.update(r, kDt);

    CHECK(f.begins == 1 && f.ends == 1);   // one frame
    CHECK(s.drawnCount() == 3);
    CHECK(f.drawn.size() == 3);
    CHECK(f.drawn[0].second == 2 && f.drawn[1].second == 3 && f.drawn[2].second == 1);   // layer 0 in registry order, then layer 5
}

static void testTexturesLoadedOncePerUrl()
{
    Registry r;
    FakeRenderer f;
    RenderSystem s(f);

    spawn(r, "ship.png", 1);
    spawn(r, "ship.png", 2);
    spawn(r, "enemy.png", 3);
    s.update(r, kDt);
    s.update(r, kDt);

    CHECK(f.loaded.size() == 2);   // ship.png shared, nothing reloaded on the second frame
    CHECK(f.drawn[0].first == f.drawn[1].first);
    CHECK(f.drawn[0].first != 0);
}

static void testFailedLoadIsSkippedAndNotRetried()
{
    Registry r;
    FakeRenderer f;
    RenderSystem s(f);

    spawn(r, "missing.png", 1);
    spawn(r, "ok.png", 2);
    s.update(r, kDt);
    s.update(r, kDt);

    CHECK(s.drawnCount() == 1);                // only the valid sprite
    int missing = 0;
    for (const auto& path : f.loaded)
        if (path == "missing.png")
            ++missing;
    CHECK(missing == 1);                       // the failure is cached, not retried every frame
}

static void testIgnoresIncompleteAndDeadEntities()
{
    Registry r;
    FakeRenderer f;
    RenderSystem s(f);

    EntityHandle noTransform = r.createEntity();
    r.addComponent(noTransform, std::make_unique<Sprite>("a.png"));
    EntityHandle noSprite = r.createEntity();
    r.addComponent(noSprite, std::make_unique<Transform2D>(1, 1));
    EntityHandle dead = spawn(r, "b.png", 9);
    r.destroyEntity(dead);
    spawn(r, "c.png", 4);
    s.update(r, kDt);

    CHECK(s.drawnCount() == 1);
    CHECK(f.drawn.size() == 1 && f.drawn[0].second == 4);
}

static void testClosedWindowDrawsNothing()
{
    Registry r;
    FakeRenderer f;
    RenderSystem s(f);

    spawn(r, "a.png", 1);
    f.open = false;
    s.update(r, kDt);

    CHECK(f.begins == 0 && f.ends == 0);
    CHECK(s.drawnCount() == 0);
    CHECK(f.loaded.empty());
}

static void testTransformScaleIsPassedToRenderer()
{
    Registry r;
    FakeRenderer f;
    RenderSystem s(f);

    EntityHandle h = spawn(r, "ship.png", 1);
    auto* t = static_cast<Transform2D*>(r.getComponent(h, typeid(Transform2D)));
    t->scaleX = 2.f;
    t->scaleY = 0.5f;
    s.update(r, kDt);

    CHECK(f.scales.size() == 1);
    CHECK(f.scales[0].first == 2.f && f.scales[0].second == 0.5f);
}

static void testTextsAreDrawnWithSprites()
{
    Registry r;
    FakeRenderer f;
    RenderSystem s(f);

    EntityHandle t = r.createEntity();
    r.addComponent(t, std::make_unique<Text>("score", 24, 10));
    r.addComponent(t, std::make_unique<Transform2D>(7, 0, 1.f, 2.f));
    EntityHandle empty = r.createEntity();
    r.addComponent(empty, std::make_unique<Text>(""));
    r.addComponent(empty, std::make_unique<Transform2D>(1, 1));
    spawn(r, "ship.png", 1, 20);
    s.update(r, kDt);

    CHECK(s.drawnCount() == 2);                  // the empty text is skipped
    CHECK(f.texts.size() == 1);
    CHECK(std::get<0>(f.texts[0]) == "score" && std::get<1>(f.texts[0]) == 7 && std::get<2>(f.texts[0]) == 2.f);
    CHECK(f.order == "ts");                      // text (layer 10) before the sprite (layer 20)
}

static void testRectsAreDrawnInLayerOrder()
{
    Registry r;
    FakeRenderer f;
    RenderSystem s(f);

    spawn(r, "ship.png", 1, 0);
    EntityHandle star = r.createEntity();
    r.addComponent(star, std::make_unique<Rect>(2.f, 2.f, -1));
    r.addComponent(star, std::make_unique<Transform2D>(5, 0, 3.f, 3.f));
    EntityHandle empty = r.createEntity();
    r.addComponent(empty, std::make_unique<Rect>(0.f, 4.f));
    r.addComponent(empty, std::make_unique<Transform2D>(1, 1));
    s.update(r, kDt);

    CHECK(s.drawnCount() == 2);                  // the zero-width rect is skipped
    CHECK(f.order == "rs");                      // rect (layer -1) behind the sprite (layer 0)
    CHECK(f.rects.size() == 1 && f.rects[0].first == 6.f && f.rects[0].second == 5);
}

static void testRunsInRenderPhaseOfTheEngine()
{
    Engine e;
    FakeRenderer f;

    e.scheduler().add<RenderSystem>(Phase::Render, f);
    spawn(e.registry(), "ship.png", 1);

    e.step(Clock::Duration{3.5f / 60.0f});   // 3 simulation ticks, but a single rendered frame
    CHECK(f.begins == 1 && f.ends == 1);
    CHECK(f.drawn.size() == 1);
}

int main()
{
    testDrawsInLayerOrder();
    testTexturesLoadedOncePerUrl();
    testFailedLoadIsSkippedAndNotRetried();
    testIgnoresIncompleteAndDeadEntities();
    testClosedWindowDrawsNothing();
    testTransformScaleIsPassedToRenderer();
    testTextsAreDrawnWithSprites();
    testRectsAreDrawnInLayerOrder();
    testRunsInRenderPhaseOfTheEngine();
    return TEST_MAIN_END();
}
