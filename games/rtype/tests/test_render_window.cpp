/*
** R-Type
** File description:
** test_render_window
*/

// Opens a real Raylib window and draws a sprite of the game assets through the RenderSystem.
// Needs a display (X11/Wayland, or `xvfb-run`): without one the test is skipped (exit code 77).

#include "RaylibRenderer.hpp"
#include "RenderSystem.hpp"
#include "Engine.hpp"
#include "TestUtils.hpp"
#include <raylib.h>
#include <rlgl.h>

#ifndef RTYPE_ASSETS_DIR
#error "RTYPE_ASSETS_DIR must be defined by CMake"
#endif

static const int kW = 640;
static const int kH = 360;
static const std::string kSheet = std::string(RTYPE_ASSETS_DIR) + "/sprites/r-typesheet1.gif";

// Forwards everything to the real renderer and, just before the frame is presented,
// counts the pixels that differ from the clear colour and optionally saves a screenshot.
class CapturingRenderer : public IRenderer {
public:
    CapturingRenderer(IRenderer& inner) : _inner(inner) {}

    bool isOpen() const override { return _inner.isOpen(); }
    uint32_t loadTexture(const std::string& path) override { return _inner.loadTexture(path); }
    void beginFrame() override { _inner.beginFrame(); }
    void drawSprite(const Sprite& s, float x, float y, float sx, float sy) override { _inner.drawSprite(s, x, y, sx, sy); }
    void drawText(const Text& text, const Transform2D& t) override { _inner.drawText(text, t); }
    void drawRect(const Rect& rect, const Transform2D& t) override { _inner.drawRect(rect, t); }
    void endFrame() override
    {
        rlDrawRenderBatchActive();   // Raylib batches draw calls: flush them before reading the screen
        Image img = LoadImageFromScreen();
        Color* px = LoadImageColors(img);
        size_t n = static_cast<size_t>(img.width) * static_cast<size_t>(img.height);

        _litPixels = 0;
        for (size_t i = 0; i < n; ++i)
            if (px[i].r != px[0].r || px[i].g != px[0].g || px[i].b != px[0].b)
                ++_litPixels;
        if (!_screenshot.empty())
            ExportImage(img, _screenshot.c_str());
        UnloadImageColors(px);
        UnloadImage(img);
        _inner.endFrame();
    }

    size_t litPixels() const { return _litPixels; }
    void saveScreenshotTo(const std::string& path) { _screenshot = path; }

private:
    IRenderer& _inner;
    size_t _litPixels = 0;
    std::string _screenshot;
};

static void testLoadTexture(IRenderer& r)
{
    uint32_t good = r.loadTexture(kSheet);

    CHECK(good != 0);
    CHECK(r.loadTexture("does/not/exist.png") == 0);   // no cache here: RessourceManager dedups
}

static void testDrawsRealSprite(RaylibRenderer& raylib)
{
    CapturingRenderer capture(raylib);
    Engine e;

    e.scheduler().add<RenderSystem>(Phase::Render, capture);
    EntityHandle h = e.registry().createEntity();
    // Whole spritesheet when the area is left at 0: big enough to light up many pixels.
    e.registry().addComponent(h, std::make_unique<Sprite>(kSheet));
    e.registry().addComponent(h, std::make_unique<Transform2D>(20.f, 10.f));

    if (const char* shot = std::getenv("RTYPE_SCREENSHOT"))
        capture.saveScreenshotTo(shot);
    for (int i = 0; i < 5 && capture.isOpen(); ++i)
        e.step(Clock::Duration{1.0f / 60.0f});

    CHECK(capture.isOpen());
    CHECK(capture.litPixels() > 1000);   // something was really drawn on screen
}

static void testDrawsText(RaylibRenderer& raylib)
{
    CapturingRenderer capture(raylib);
    Engine e;

    e.scheduler().add<RenderSystem>(Phase::Render, capture);
    EntityHandle h = e.registry().createEntity();
    e.registry().addComponent(h, std::make_unique<Text>("R-TYPE", 48));
    e.registry().addComponent(h, std::make_unique<Transform2D>(20.f, 10.f));
    e.step(Clock::Duration{1.0f / 60.0f});

    CHECK(capture.litPixels() > 200);   // the glyphs are really on screen
}

static void testEmptyWorldDrawsNothing(RaylibRenderer& raylib)
{
    CapturingRenderer capture(raylib);
    Engine e;

    e.scheduler().add<RenderSystem>(Phase::Render, capture);
    e.step(Clock::Duration{1.0f / 60.0f});
    CHECK(capture.litPixels() == 0);   // only the clear colour
}

// A red rectangle drawn over the whole frame: the color of the pixel in the middle of the window.
static Color drawRed(RaylibRenderer& raylib)
{
    Rect red(static_cast<float>(kW), static_cast<float>(kH));

    red.r = 255;
    red.g = 0;
    red.b = 0;
    raylib.beginFrame();
    raylib.drawRect(red, Transform2D{0.f, 0.f});
    rlDrawRenderBatchActive();
    Image img = LoadImageFromScreen();
    const Color center = GetImageColor(img, img.width / 2, img.height / 2);

    UnloadImage(img);
    raylib.endFrame();
    return center;
}

// The color blind filter really runs on the GPU: red, which a deuteranope confuses with green,
// gets some blue and green; back to the plain red once the filter is off.
static void testColorFilter(RaylibRenderer& raylib)
{
    Color plain = drawRed(raylib);
    CHECK(plain.r > 200 && plain.g < 10 && plain.b < 10);

    raylib.setColorFilter(ColorFilter::Deuteranopia);
    CHECK(raylib.colorFilter() == ColorFilter::Deuteranopia);
    Color filtered = drawRed(raylib);
    CHECK(filtered.r > 200 && filtered.g > 30 && filtered.b > 100);

    raylib.setColorFilter(ColorFilter::None);
    plain = drawRed(raylib);
    CHECK(plain.r > 200 && plain.g < 10 && plain.b < 10);
}

int main()
{
    SetTraceLogLevel(LOG_ERROR);
    RaylibRenderer renderer(kW, kH, "R-Type render test");

    if (!renderer.isOpen()) {
        std::puts("SKIP: no display available");
        return 77;
    }
    testLoadTexture(renderer);
    testDrawsRealSprite(renderer);
    testDrawsText(renderer);
    testEmptyWorldDrawsNothing(renderer);
    testColorFilter(renderer);
    return TEST_MAIN_END();
}
