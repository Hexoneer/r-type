/*
** R-Type
** File description:
** test_boss_music
*/

// The music of the client scenes (Scene/Scenes.cpp): the level music, the "boss_music" while the boss is on
// the screen, and no restart when the same GameStatus comes again and again.
#include "Scene/Scenes.hpp"
#include "TestUtils.hpp"

#include <filesystem>
#include <fstream>
#include <map>
#include <nlohmann/json.hpp>

// Headless device: records the musics asked for, opens no audio device.
class FakeAudio : public IAudio {
public:
    std::map<std::string, uint32_t> ids;
    std::vector<uint32_t> musics;   // in play order
    int stops = 0;

    bool isReady() const override { return true; }
    uint32_t load(const std::string &path) { return ids.emplace(path, static_cast<uint32_t>(ids.size() + 1)).first->second; }
    uint32_t loadSound(const std::string &path) override { return load(path); }
    uint32_t loadMusic(const std::string &path) override { return load(path); }
    void playSound(uint32_t, float) override {}
    void playMusic(uint32_t m, bool) override { musics.push_back(m); }
    void stopMusic() override { ++stops; }
    void setMusicVolume(float) override {}
    void setMasterVolume(float) override {}
    void update() override {}
};

// Stands for the systems the scenes list (Interpolation, NameTag...): only their names are checked.
class Idle : public ISystem {
public:
    void update(Registry &, Clock::Duration) override {}
};

static void addSceneSystems(Scheduler &scheduler)
{
    std::vector<std::string> files = {rtype::client::MENU_SCENE_FILE};

    for (const std::string &path : Scene::loadList(rtype::client::LEVEL_LIST_FILE))
        files.push_back(path);
    for (const std::string &path : files) {
        std::ifstream file(path);
        for (const auto &name : nlohmann::json::parse(file).value("systems", nlohmann::json::array()))
            if (!scheduler.hasSceneSystem(name.get<std::string>()))
                scheduler.addSceneSystem<Idle>(name.get<std::string>(), Phase::Logic);
    }
}

static std::string field(const std::string &scene, const char *key)
{
    std::ifstream file(scene);
    const nlohmann::json json = nlohmann::json::parse(file);

    return json.value(key, "");
}

int main()
{
    // The scene files are read from the folder of the game, as the client does.
    std::filesystem::current_path(RTYPE_DIR);
    const std::string level1 = field("scenes/level1.json", "music");
    const std::string boss1 = field("scenes/level1.json", "boss_music");
    const std::string level2 = field("scenes/level2.json", "music");
    CHECK(!level1.empty() && !boss1.empty() && !level2.empty());

    FakeAudio device;
    RessourceManager assets;
    // The musics of the scenes, whether their files are there or not: only the names matter here.
    for (const std::string &name : {field("scenes/menu.json", "music"), level1, boss1, level2})
        assets.registerAsset(AssetType::Music, name, name + ".ogg");
    AudioSystem audio(device, &assets);
    Scheduler scheduler;
    Registry registry;
    addSceneSystems(scheduler);
    rtype::client::GameScenes scenes(scheduler, audio, assets);
    auto played = [&] {
        audio.update(registry, Clock::Duration{0.f});
        return device.musics.empty() ? 0u : device.musics.back();
    };
    auto id = [&](const std::string &name) { return device.ids.at(name + ".ogg"); };

    scenes.load();
    scenes.enterLevel(registry, 0);
    CHECK(played() == id(level1));

    // The boss shows up: its music, once, whatever the number of GameStatus.
    std::size_t count = device.musics.size();
    for (int i = 0; i < 5; ++i)
        scenes.setBoss(true);
    CHECK(played() == id(boss1) && device.musics.size() == count + 1 && scenes.bossMusicPlaying());

    // Beaten: silence, once, until the next level brings its music.
    const int stops = device.stops;
    for (int i = 0; i < 5; ++i)
        scenes.setBoss(false);
    played();
    CHECK(device.stops == stops + 1 && device.musics.size() == count + 1 && !scenes.bossMusicPlaying());
    scenes.enterLevel(registry, 1);
    CHECK(played() == id(level2));

    // Game over during the boss of level 1: silence, then the new game starts the level music again.
    scenes.enterLevel(registry, 0);
    played();
    scenes.setBoss(true);
    CHECK(played() == id(boss1));
    scenes.setBoss(false);   // the GameStatus of the game over: no more boss
    scenes.restartMusic();
    CHECK(played() == id(level1) && !scenes.bossMusicPlaying());

    // Leaving the game during the boss: the menu music, and a new level starts without the boss music.
    scenes.setBoss(true);
    played();
    scenes.enterMenu(registry);
    played();
    scenes.enterLevel(registry, 0);
    CHECK(played() == id(level1) && !scenes.bossMusicPlaying());

    // A boss music missing from assets/sounds: the level music goes on, nothing is stopped.
    {
        FakeAudio quiet;
        RessourceManager few;
        few.registerAsset(AssetType::Music, level1, level1 + ".ogg");
        AudioSystem levelOnly(quiet, &few);
        Scheduler other;
        addSceneSystems(other);
        rtype::client::GameScenes noBoss(other, levelOnly, few);

        noBoss.load();
        noBoss.enterLevel(registry, 0);
        levelOnly.update(registry, Clock::Duration{0.f});
        const std::size_t before = quiet.musics.size();
        noBoss.setBoss(true);
        noBoss.setBoss(false);
        levelOnly.update(registry, Clock::Duration{0.f});
        CHECK(quiet.musics.size() == before && quiet.stops == 0 && !noBoss.bossMusicPlaying());
    }
    return TEST_MAIN_END();
}
