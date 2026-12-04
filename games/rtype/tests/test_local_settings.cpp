/*
** R-Type
** File description:
** test_local_settings
*/

// Settings file of the client (OPTIONS values and last username, kept between two launches).
#include "Menu/LocalSettings.hpp"
#include "TestUtils.hpp"

#include <filesystem>
#include <fstream>

using rtype::protocol::CONTROL_KEYS;
using rtype::protocol::Settings;

static void write(const std::string &path, const std::string &content)
{
    std::ofstream(path, std::ios::trunc) << content;
}

int main()
{
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "rtype_test_local_settings";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    const std::string path = (dir / "client_settings.json").string();

    // No file yet (first launch): nothing, the menu keeps its defaults.
    LocalSettings::Data data = LocalSettings::load(path);
    CHECK(!data.settings);
    CHECK(data.username.empty());

    // Saved, then read back as it was, without the temporary file.
    Settings settings;
    settings.masterVolume = 90;
    settings.musicVolume = 30;
    settings.effectsVolume = 70;
    settings.width = 1920;
    settings.height = 1080;
    settings.fullscreen = true;
    settings.colorblind = 2;
    settings.keys = {26, 22, 17, 4, 11, 3};
    settings.voiceVolume = 20;
    CHECK(LocalSettings::save(path, {settings, "alice"}));
    CHECK(!std::filesystem::exists(path + ".tmp"));
    data = LocalSettings::load(path);
    CHECK(data.settings == settings);
    CHECK(data.username == "alice");

    // Saved again over it: replaced.
    CHECK(LocalSettings::save(path, {std::nullopt, "bob"}));
    data = LocalSettings::load(path);
    CHECK(!data.settings);
    CHECK(data.username == "bob");

    // A broken file: nothing, no exception.
    write(path, "{ not json");
    data = LocalSettings::load(path);
    CHECK(!data.settings);
    CHECK(data.username.empty());

    // Settings out of range or of the wrong type: ignored, the username kept.
    write(path, R"({"username": "carol", "settings": {"master_volume": 100, "music_volume": 250, "effects_volume": 100,
                    "width": 1280, "height": 720, "fullscreen": false}})");
    data = LocalSettings::load(path);
    CHECK(!data.settings);
    CHECK(data.username == "carol");
    write(path, R"({"settings": {"master_volume": 100, "music_volume": 50, "effects_volume": 100,
                    "width": 100, "height": 720, "fullscreen": false}})");
    CHECK(!LocalSettings::load(path).settings);
    write(path, R"({"settings": {"master_volume": 100, "music_volume": 50, "effects_volume": 100,
                    "width": 1280, "height": 720, "fullscreen": 1}})");
    CHECK(!LocalSettings::load(path).settings);
    // Written before the color blind mode and the keys: their defaults.
    write(path, R"({"settings": {"master_volume": 100, "music_volume": 50, "effects_volume": 100,
                    "width": 1280, "height": 720, "fullscreen": false}})");
    data = LocalSettings::load(path);
    CHECK(data.settings && data.settings->colorblind == 0 && data.settings->keys == (std::array<uint16_t, CONTROL_KEYS>{})
          && data.settings->voiceVolume == 100);
    // Written before the talk key: it keeps its default.
    write(path, R"({"settings": {"master_volume": 100, "music_volume": 50, "effects_volume": 100,
                    "width": 1280, "height": 720, "fullscreen": false, "keys": [1, 2, 3, 4, 5]}})");
    data = LocalSettings::load(path);
    CHECK(data.settings && data.settings->keys == (std::array<uint16_t, CONTROL_KEYS>{1, 2, 3, 4, 5, 0}));
    write(path, R"({"settings": {"master_volume": 100, "music_volume": 50, "effects_volume": 100,
                    "width": 1280, "height": 720, "fullscreen": false, "voice_volume": 101}})");
    CHECK(!LocalSettings::load(path).settings);
    write(path, R"({"settings": {"master_volume": 100, "music_volume": 50, "effects_volume": 100,
                    "width": 1280, "height": 720, "fullscreen": false, "colorblind": 4}})");
    CHECK(!LocalSettings::load(path).settings);
    write(path, R"({"settings": {"master_volume": 100, "music_volume": 50, "effects_volume": 100,
                    "width": 1280, "height": 720, "fullscreen": false, "keys": [1, 2, 3]}})");
    CHECK(!LocalSettings::load(path).settings);
    write(path, R"({"username": 42})");
    CHECK(LocalSettings::load(path).username.empty());

    std::filesystem::remove_all(dir);
    return TEST_MAIN_END();
}
