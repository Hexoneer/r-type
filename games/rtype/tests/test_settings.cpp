/*
** R-Type
** File description:
** test_settings
*/

// Settings stored in the accounts (AccountStore) and the messages that carry them.
#include "auth/AccountStore.hpp"
#include "protocol/Messages.hpp"
#include "TestUtils.hpp"

#include <filesystem>

using namespace rtype::protocol;
using rtype::server::AccountStore;

template <typename Msg>
static std::vector<uint8_t> encode(const Msg &msg)
{
    BinaryWriter writer;

    msg.serialize(writer);
    return writer.getData();
}

template <typename Msg>
static bool refusedBySerialize(const Msg &msg)
{
    try {
        encode(msg);
    } catch (const ProtocolError &) {
        return true;
    }
    return false;
}

static Settings someSettings()
{
    Settings settings;

    settings.masterVolume = 80;
    settings.musicVolume = 0;
    settings.effectsVolume = 100;
    settings.width = 2560;
    settings.height = 1440;
    settings.fullscreen = true;
    return settings;
}

static void testMessages()
{
    const Settings settings = someSettings();

    // Round trips.
    auto request = decode<SettingsRequestMsg>(OpCode::SettingsRequest, encode(SettingsRequestMsg(0x1122334455667788)));
    CHECK(request && request->token == 0x1122334455667788);

    auto save = decode<SettingsSaveMsg>(OpCode::SettingsSave, encode(SettingsSaveMsg(42, settings)));
    CHECK(save && save->token == 42 && save->settings == settings);
    CHECK(encode(SettingsSaveMsg(42, settings)).size() == 30);

    // The color blind mode and the keys travel with the rest.
    Settings custom = settings;
    custom.colorblind = MAX_COLORBLIND;
    custom.keys = {26, 22, 17, MAX_KEY_CODE, 0, 3};
    custom.voiceVolume = 40;
    save = decode<SettingsSaveMsg>(OpCode::SettingsSave, encode(SettingsSaveMsg(42, custom)));
    CHECK(save && save->settings == custom);
    Settings shouting = settings;
    shouting.voiceVolume = MAX_VOLUME + 1;
    CHECK(!isValidSettings(shouting));
    CHECK(refusedBySerialize(SettingsSaveMsg(42, shouting)));
    Settings blind = settings;
    blind.colorblind = MAX_COLORBLIND + 1;
    CHECK(!isValidSettings(blind));
    CHECK(refusedBySerialize(SettingsSaveMsg(42, blind)));
    Settings strange = settings;
    strange.keys[4] = MAX_KEY_CODE + 1;
    CHECK(!isValidSettings(strange));

    auto stored = decode<SettingsMsg>(OpCode::Settings, encode(SettingsMsg(settings)));
    CHECK(stored && stored->settings == settings);
    auto none = decode<SettingsMsg>(OpCode::Settings, encode(SettingsMsg()));
    CHECK(none && !none->settings);
    CHECK(encode(SettingsMsg()).size() == 1);

    // The bounds, from both sides.
    CHECK(isValidSettings(Settings()));
    Settings loud = settings;
    loud.musicVolume = 101;
    CHECK(!isValidSettings(loud));
    CHECK(refusedBySerialize(SettingsSaveMsg(42, loud)));
    CHECK(refusedBySerialize(SettingsMsg(loud)));
    Settings narrow = settings;
    narrow.width = 100;
    CHECK(!isValidSettings(narrow));
    CHECK(refusedBySerialize(SettingsSaveMsg(42, narrow)));
    Settings huge = settings;
    huge.height = MAX_WINDOW_HEIGHT + 1;
    CHECK(!isValidSettings(huge));

    // Payload of SettingsSave: token (8), master, music, effects, width (2), height (2), fullscreen,
    // color blind, 6 keys (2 each), voice.
    std::vector<uint8_t> bad = encode(SettingsSaveMsg(42, settings));
    bad[8] = 101;
    CHECK(!decode<SettingsSaveMsg>(OpCode::SettingsSave, bad));
    bad = encode(SettingsSaveMsg(42, settings));
    bad[11] = 100;
    bad[12] = 0;
    CHECK(!decode<SettingsSaveMsg>(OpCode::SettingsSave, bad));
    bad = encode(SettingsSaveMsg(42, settings));
    bad[15] = 2;
    CHECK(!decode<SettingsSaveMsg>(OpCode::SettingsSave, bad));
    bad = encode(SettingsSaveMsg(42, settings));
    bad[16] = MAX_COLORBLIND + 1;
    CHECK(!decode<SettingsSaveMsg>(OpCode::SettingsSave, bad));
    bad = encode(SettingsSaveMsg(42, settings));
    bad[25] = 0xFF;
    bad[26] = 0xFF;
    CHECK(!decode<SettingsSaveMsg>(OpCode::SettingsSave, bad));
    bad = encode(SettingsSaveMsg(42, settings));
    bad[29] = MAX_VOLUME + 1;
    CHECK(!decode<SettingsSaveMsg>(OpCode::SettingsSave, bad));
    bad = encode(SettingsSaveMsg(42, settings));
    bad.pop_back();
    CHECK(!decode<SettingsSaveMsg>(OpCode::SettingsSave, bad));

    // hasSettings: 0 or 1, and nothing after a 0.
    bad = encode(SettingsMsg(settings));
    bad[0] = 2;
    CHECK(!decode<SettingsMsg>(OpCode::Settings, bad));
    bad[0] = 0;
    CHECK(!decode<SettingsMsg>(OpCode::Settings, bad));
    CHECK(!decode<SettingsMsg>(OpCode::Settings, {1}));

    CHECK(!isReliable(OpCode::SettingsRequest));
    CHECK(!isReliable(OpCode::SettingsSave));
    CHECK(!isReliable(OpCode::Settings));
}

static void testStore(const std::string &path)
{
    AccountStore store(path);
    Settings settings = someSettings();

    settings.colorblind = 2;
    settings.keys = {26, 22, 17, 4, 11, 3};
    settings.voiceVolume = 60;

    store.load();
    CHECK(store.registerAccount("alice", "password1") == AuthResult::Ok);

    // Never saved: the client keeps its defaults.
    CHECK(!store.getSettings("alice"));
    CHECK(!store.getSettings("nobody"));
    CHECK(!store.setSettings("nobody", settings));

    Settings loud = settings;
    loud.effectsVolume = 101;
    CHECK(!store.setSettings("alice", loud));
    CHECK(!store.getSettings("alice"));

    CHECK(store.setSettings("alice", settings));
    CHECK(store.getSettings("alice") == settings);

    // Saved: a new store reads them back.
    AccountStore reloaded(path);
    reloaded.load();
    CHECK(reloaded.getSettings("alice") == settings);

    // The same settings again do not write the database: removed, it stays removed.
    std::filesystem::remove(path);
    CHECK(!store.setSettings("alice", settings));
    CHECK(!std::filesystem::exists(path));

    Settings quieter = settings;
    quieter.masterVolume = 10;
    CHECK(store.setSettings("alice", quieter));
    CHECK(std::filesystem::exists(path));
    CHECK(store.getSettings("alice") == quieter);
}

static void testDatabase(const std::string &path)
{
    // Written before the settings, or with invalid ones: the account is kept, without settings.
    {
        std::ofstream file(path, std::ios::trunc);
        const std::string hash(rtype::server::SHA256_HEX_LENGTH, 'a');

        file << R"({"accounts": [)"
             << R"({"username": "old_one", "salt": "00ff", "hash": ")" << hash << R"("},)"
             << R"({"username": "loud_one", "salt": "00ff", "hash": ")" << hash << R"(", "settings": )"
             << R"({"master_volume": 101, "music_volume": 50, "effects_volume": 50, "width": 1280, "height": 720, "fullscreen": false}},)"
             << R"({"username": "fine_one", "salt": "00ff", "hash": ")" << hash << R"(", "settings": )"
             << R"({"master_volume": 80, "music_volume": 0, "effects_volume": 100, "width": 2560, "height": 1440, "fullscreen": true}},)"
             << R"({"username": "blind_one", "salt": "00ff", "hash": ")" << hash << R"(", "settings": )"
             << R"({"master_volume": 80, "music_volume": 0, "effects_volume": 100, "width": 2560, "height": 1440, "fullscreen": true,)"
             << R"( "colorblind": 9}},)"
             << R"({"username": "keys_one", "salt": "00ff", "hash": ")" << hash << R"(", "settings": )"
             << R"({"master_volume": 80, "music_volume": 0, "effects_volume": 100, "width": 2560, "height": 1440, "fullscreen": true,)"
             << R"( "colorblind": 1, "keys": [1, 2, 3, 4, 5]}},)"
             << R"({"username": "voice_one", "salt": "00ff", "hash": ")" << hash << R"(", "settings": )"
             << R"({"master_volume": 80, "music_volume": 0, "effects_volume": 100, "width": 2560, "height": 1440, "fullscreen": true,)"
             << R"( "keys": [1, 2, 3, 4, 5, 6], "voice_volume": 30}},)"
             << R"({"username": "loud_voice", "salt": "00ff", "hash": ")" << hash << R"(", "settings": )"
             << R"({"master_volume": 80, "music_volume": 0, "effects_volume": 100, "width": 2560, "height": 1440, "fullscreen": true,)"
             << R"( "voice_volume": 101}},)"
             << R"({"username": "few_keys", "salt": "00ff", "hash": ")" << hash << R"(", "settings": )"
             << R"({"master_volume": 80, "music_volume": 0, "effects_volume": 100, "width": 2560, "height": 1440, "fullscreen": true,)"
             << R"( "keys": [1, 2, 3, 4]}})"
             << "]}";
    }
    AccountStore store(path);

    store.load();
    CHECK(!store.getSettings("old_one"));
    CHECK(!store.getSettings("loud_one"));
    // Saved before the color blind mode and the keys: their defaults.
    CHECK(store.getSettings("fine_one") == someSettings());
    CHECK(!store.getSettings("blind_one"));
    Settings withKeys = someSettings();
    withKeys.colorblind = 1;
    // Saved before the talk key and the voice volume: their defaults.
    withKeys.keys = {1, 2, 3, 4, 5, 0};
    CHECK(store.getSettings("keys_one") == withKeys);
    Settings withVoice = someSettings();
    withVoice.keys = {1, 2, 3, 4, 5, 6};
    withVoice.voiceVolume = 30;
    CHECK(store.getSettings("voice_one") == withVoice);
    CHECK(!store.getSettings("loud_voice"));
    CHECK(!store.getSettings("few_keys"));
    CHECK(store.setSettings("old_one", someSettings()));
}

int main()
{
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "rtype_test_settings";

    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    testMessages();
    testStore((dir / "accounts.json").string());
    testDatabase((dir / "old_accounts.json").string());
    std::filesystem::remove_all(dir);
    return TEST_MAIN_END();
}
