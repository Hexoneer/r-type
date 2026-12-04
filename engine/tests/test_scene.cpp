/*
** R-Type
** File description:
** test_scene
*/

#include "system/Scene.hpp"
#include "TestUtils.hpp"
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

class Counter : public ISystem {
public:
    explicit Counter(int& count) : count(count) {}
    void update(Registry&, Clock::Duration) override { ++count; }
    int& count;
};

template <typename F>
static bool throws(F&& f)
{
    try {
        f();
    } catch (const std::runtime_error&) {
        return true;
    }
    return false;
}

static void write(const std::string& path, const std::string& content)
{
    std::ofstream(path, std::ios::trunc) << content;
}

int main()
{
    Registry registry;
    Scheduler scheduler;
    SceneManager scenes(scheduler);
    std::vector<std::string> log;
    int everywhere = 0, tilt = 0, tags = 0;
    const Clock::Duration dt{1.0f / 60.0f};
    auto tick = [&] { scheduler.tick(registry, dt, Phase::Logic, Phase::Logic); };

    scheduler.add<Counter>(Phase::Logic, everywhere);
    scheduler.addSceneSystem<Counter>("Tilt", Phase::Logic, tilt);
    scheduler.addSceneSystem<Counter>("Tags", Phase::Logic, tags);
    CHECK(scheduler.hasSceneSystem("Tilt") && !scheduler.hasSceneSystem("Nope"));

    // No scene yet: only the systems added with add().
    tick();
    CHECK(everywhere == 1 && tilt == 0 && tags == 0);

    scenes.onEnter([&log](const Scene& scene, Registry&) { log.push_back("enter " + scene.name); });
    scenes.onExit([&log](const Scene& scene, Registry&) { log.push_back("exit " + scene.name); });
    scenes.add({"menu", {}, {}, {}});
    scenes.add({"level", {"Tilt", "Tags"}, {{"music", "Battle"}}, {}});

    scenes.change("menu", registry);
    tick();
    CHECK(everywhere == 2 && tilt == 0 && tags == 0);

    scenes.change("level", registry);
    tick();
    CHECK(everywhere == 3 && tilt == 1 && tags == 1);
    CHECK(scenes.find("level")->data.at("music") == "Battle");

    scenes.change("level", registry);   // already there: nothing happens
    CHECK(log == (std::vector<std::string>{"enter menu", "exit menu", "enter level"}));
    CHECK(scenes.current() == "level");

    // Unknown scene, unknown system: refused, the current scene unchanged.
    CHECK(throws([&] { scenes.change("nowhere", registry); }));
    CHECK(throws([&] { scenes.add({"broken", {"Typo"}, {}, {}}); }));
    CHECK(!scenes.find("broken"));
    CHECK(scenes.current() == "level");

    // Scene files: "name" and "systems" are required, the other fields kept in data.
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "rtype_test_scene";
    std::filesystem::create_directories(dir);
    const std::string path = (dir / "scene.json").string();

    write(path, R"({"name": "boss", "systems": ["Tilt"], "music": "Boss", "waves": {"pause": 2.0}})");
    const Scene& boss = scenes.load(path);
    CHECK(boss.name == "boss" && boss.systems == std::vector<std::string>{"Tilt"});
    CHECK(boss.data.at("waves").at("pause") == 2.0);
    CHECK(boss.path == path);
    scenes.change("boss", registry);
    tick();
    CHECK(tilt == 2 && tags == 1);

    write(path, R"({"name": "boss"})");
    CHECK(throws([&] { Scene::load(path); }));
    write(path, R"({"name": "", "systems": []})");
    CHECK(throws([&] { Scene::load(path); }));
    write(path, "{ not json");
    CHECK(throws([&] { Scene::load(path); }));
    CHECK(throws([&] { Scene::load((dir / "missing.json").string()); }));

    std::filesystem::remove_all(dir);
    return TEST_MAIN_END();
}
