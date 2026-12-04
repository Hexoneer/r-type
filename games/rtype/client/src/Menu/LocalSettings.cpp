/*
** R-Type
** File description:
** LocalSettings
*/

#include "LocalSettings.hpp"
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>

namespace {
    // Same fields and names as the "settings" of an account in the database of the server.
    std::optional<rtype::protocol::Settings> readSettings(const nlohmann::json &entry)
    {
        using rtype::protocol::Settings;

        auto number = [&entry](const char *key, uint64_t max) -> std::optional<uint64_t> {
            if (!entry.contains(key) || !entry[key].is_number_unsigned() || entry[key].get<uint64_t>() > max)
                return std::nullopt;
            return entry[key].get<uint64_t>();
        };

        if (!entry.is_object() || !entry.contains("fullscreen") || !entry["fullscreen"].is_boolean())
            return std::nullopt;
        const auto master = number("master_volume", UINT8_MAX);
        const auto music = number("music_volume", UINT8_MAX);
        const auto effects = number("effects_volume", UINT8_MAX);
        const auto width = number("width", UINT16_MAX);
        const auto height = number("height", UINT16_MAX);

        if (!master || !music || !effects || !width || !height)
            return std::nullopt;
        Settings settings;

        settings.masterVolume = static_cast<uint8_t>(*master);
        settings.musicVolume = static_cast<uint8_t>(*music);
        settings.effectsVolume = static_cast<uint8_t>(*effects);
        settings.width = static_cast<uint16_t>(*width);
        settings.height = static_cast<uint16_t>(*height);
        settings.fullscreen = entry["fullscreen"].get<bool>();
        // Written before the color blind mode and the keys: their defaults.
        if (entry.contains("colorblind")) {
            const auto colorblind = number("colorblind", UINT8_MAX);

            if (!colorblind)
                return std::nullopt;
            settings.colorblind = static_cast<uint8_t>(*colorblind);
        }
        if (entry.contains("keys")) {
            const nlohmann::json &keys = entry["keys"];

            // One key less: written before the talk key, which keeps its default.
            if (!keys.is_array() || (keys.size() != settings.keys.size() && keys.size() != settings.keys.size() - 1))
                return std::nullopt;
            for (std::size_t i = 0; i < keys.size(); ++i) {
                if (!keys[i].is_number_unsigned() || keys[i].get<uint64_t>() > UINT16_MAX)
                    return std::nullopt;
                settings.keys[i] = keys[i].get<uint16_t>();
            }
        }
        // Written before the voice volume: its default.
        if (entry.contains("voice_volume")) {
            const auto voice = number("voice_volume", UINT8_MAX);

            if (!voice)
                return std::nullopt;
            settings.voiceVolume = static_cast<uint8_t>(*voice);
        }
        if (!rtype::protocol::isValidSettings(settings))
            return std::nullopt;
        return settings;
    }
}

namespace LocalSettings {
    Data load(const std::string &path)
    {
        Data data;
        std::ifstream file(path);

        if (!file)
            return data;
        const nlohmann::json root = nlohmann::json::parse(file, nullptr, false);

        if (!root.is_object())
            return data;
        if (root.contains("settings"))
            data.settings = readSettings(root["settings"]);
        if (root.contains("username") && root["username"].is_string())
            data.username = root["username"].get<std::string>();
        return data;
    }

    bool save(const std::string &path, const Data &data)
    {
        nlohmann::json root = {{"username", data.username}};

        if (data.settings) {
            const rtype::protocol::Settings &s = *data.settings;

            root["settings"] = {{"master_volume", s.masterVolume}, {"music_volume", s.musicVolume},
                                {"effects_volume", s.effectsVolume}, {"width", s.width}, {"height", s.height},
                                {"fullscreen", s.fullscreen}, {"colorblind", s.colorblind}, {"keys", s.keys},
                                {"voice_volume", s.voiceVolume}};
        }
        const std::string tmp = path + ".tmp";
        {
            std::ofstream file(tmp, std::ios::trunc);

            if (!(file << root.dump(4) << '\n'))
                return false;
        }
        std::error_code error;

        std::filesystem::rename(tmp, path, error);
        if (error) {
            std::remove(tmp.c_str());
            return false;
        }
        return true;
    }
}
