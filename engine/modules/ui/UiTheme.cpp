/*
** R-Type
** File description:
** UiTheme
*/

#include "UiTheme.hpp"
#include <fstream>
#include <stdexcept>

namespace {
    // The colors every screen can rely on.
    const char *const REQUIRED_COLORS[] = {"text", "selected", "dim", "panel", "frame", "highlight"};

    UiColor rgba(const nlohmann::json &value)
    {
        const std::vector<int> c = value.get<std::vector<int>>();

        if (c.size() != 3 && c.size() != 4)
            throw std::runtime_error("a color is a name, [r, g, b] or [r, g, b, a]");
        for (int v : c)
            if (v < 0 || v > 255)
                throw std::runtime_error("color values go from 0 to 255");
        return {static_cast<uint8_t>(c[0]), static_cast<uint8_t>(c[1]), static_cast<uint8_t>(c[2]),
                static_cast<uint8_t>(c.size() == 4 ? c[3] : 255)};
    }
}

UiColor UiTheme::color(const std::string &name) const
{
    auto it = colors.find(name);

    if (it == colors.end())
        throw std::runtime_error("unknown color \"" + name + "\"");
    return it->second;
}

UiColor UiTheme::colorValue(const nlohmann::json &value) const
{
    if (value.is_string())
        return color(value.get<std::string>());
    return rgba(value);
}

UiTheme UiTheme::parse(const nlohmann::json &root)
{
    UiTheme theme;

    theme.font = root.value("font", "");
    theme.screenWidth = root.value("screen_width", theme.screenWidth);
    theme.screenHeight = root.value("screen_height", theme.screenHeight);
    theme.glyphWidth = root.value("glyph_width", theme.glyphWidth);
    theme.border = root.value("border", theme.border);
    theme.barPadding = root.value("bar_padding", theme.barPadding);
    theme.blinkSpeed = root.value("blink_speed", theme.blinkSpeed);
    for (const auto &[name, value] : root.at("colors").items()) {
        try {
            theme.colors[name] = rgba(value);
        } catch (const std::exception &e) {
            throw std::runtime_error("\"colors\": \"" + name + "\": " + e.what());
        }
    }
    for (const char *name : REQUIRED_COLORS)
        if (!theme.colors.count(name))
            throw std::runtime_error(std::string("\"colors\": \"") + name + "\" is required");
    for (const nlohmann::json &layer : root.value("title_layers", nlohmann::json::array()))
        theme.titleLayers.push_back({layer.at("shift").get<float>(), theme.colorValue(layer.at("color"))});
    if (root.contains("cursor")) {
        const nlohmann::json &cursor = root["cursor"];

        theme.cursor.sheet = cursor.at("sheet").get<std::string>();
        theme.cursor.x = cursor.at("x").get<float>();
        theme.cursor.y = cursor.at("y").get<float>();
        theme.cursor.w = cursor.at("w").get<float>();
        theme.cursor.h = cursor.at("h").get<float>();
        theme.cursor.scale = cursor.value("scale", theme.cursor.scale);
        theme.cursor.gap = cursor.value("gap", theme.cursor.gap);
        theme.cursor.amplitude = cursor.value("amplitude", theme.cursor.amplitude);
        theme.cursor.speed = cursor.value("speed", theme.cursor.speed);
    }
    const nlohmann::json sounds = root.value("sounds", nlohmann::json::object());

    theme.moveSound = sounds.value("move", "");
    theme.selectSound = sounds.value("select", "");
    theme.backSound = sounds.value("back", "");
    theme.soundVolume = sounds.value("volume", theme.soundVolume);
    const nlohmann::json overlay = root.value("overlay", nlohmann::json::object());

    theme.overlayLayer = overlay.value("layer", theme.overlayLayer);
    theme.overlayDim = overlay.value("dim", theme.overlayDim);
    return theme;
}

UiTheme UiTheme::load(const std::string &path)
{
    std::ifstream file(path);

    if (!file)
        throw std::runtime_error(path + ": cannot open the UI theme");
    try {
        return parse(nlohmann::json::parse(file));
    } catch (const std::exception &e) {
        throw std::runtime_error(path + ": " + e.what());
    }
}
