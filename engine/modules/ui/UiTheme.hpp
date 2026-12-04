/*
** R-Type
** File description:
** UiTheme
*/

#pragma once

#include <cstdint>
#include <nlohmann/json.hpp>
#include <string>
#include <unordered_map>
#include <vector>

/// @brief A color, each channel from 0 to 255.
class UiColor {
public:
    /// @{
    uint8_t r = 255, g = 255, b = 255, a = 255; ///< Red, green, blue and alpha.
    /// @}
};

/**
 * @brief Look shared by every screen of a game: its theme file (ui/theme.json).
 *
 * Named colors (the widgets name them), the panels, the highlight of the selected widget, the cursor
 * sprite next to it, the layers of the titles, the sounds and the overlay of the screens drawn over
 * the game. See docs/ui.md.
 */
class UiTheme {
public:
    /// @brief One pass of a title: titles are drawn once per layer, for a chrome look.
    class TitleLayer {
    public:
        float shift = 0.f;   ///< In title size units, toward the bottom-right.
        UiColor color;       ///< Color of this pass.
    };
    /// @brief Sprite drawn next to the selected widget.
    class Cursor {
    public:
        std::string sheet;   ///< Texture name; empty: no cursor.
        /// @{
        float x = 0.f, y = 0.f, w = 0.f, h = 0.f; ///< Area of the sprite in the sheet, in pixels.
        /// @}
        float scale = 2.f;        ///< Scale of the sprite.
        float gap = 100.f;        ///< From the left of a centered text without bar.
        float amplitude = 3.f;    ///< Floats up and down, in pixels.
        float speed = 4.f;        ///< Radians per second.
    };

    std::string font;             ///< Path of the font of every text.
    float screenWidth = 1280.f;   ///< Width of the virtual screen.
    float screenHeight = 720.f;   ///< Height of the virtual screen.
    float glyphWidth = 0.62f;     ///< Average glyph width for a size, without a measure function.
    std::unordered_map<std::string, UiColor> colors; ///< Named colors used by the widgets.
    float border = 3.f;           ///< Frame of the panels.
    float barPadding = 11.f;      ///< Highlight bar around the text of the selected widget.
    std::vector<TitleLayer> titleLayers; ///< Passes of the titles, back to front.
    Cursor cursor;                ///< Sprite next to the selected widget.
    /// @{
    std::string moveSound, selectSound, backSound; ///< Sounds of a move, a validation and a Back.
    /// @}
    float soundVolume = 0.7f;     ///< Volume of these sounds (0 to 1).
    int overlayLayer = 10;        ///< Added to the layers of a screen drawn over the game.
    uint8_t overlayDim = 150;     ///< Black over the game under it.
    float blinkSpeed = 3.f;       ///< Of the blinking labels.

    /// @brief Reads a color.
    /// @param value A name of "colors", or [r, g, b] / [r, g, b, a].
    /// @return The color.
    /// @throws std::runtime_error For an unknown name or a wrong array.
    UiColor colorValue(const nlohmann::json &value) const;
    /// @brief A named color.
    /// @param name A name of "colors".
    /// @return The color.
    /// @throws std::runtime_error For an unknown name.
    UiColor color(const std::string &name) const;

    /// @brief Reads a theme file.
    /// @param path Path of the file.
    /// @return The theme.
    /// @throws std::runtime_error Naming the file and the field.
    static UiTheme load(const std::string &path);
    /// @brief Reads a theme from JSON already parsed.
    /// @param root Content of a theme file.
    /// @return The theme.
    /// @throws std::runtime_error Naming the field.
    static UiTheme parse(const nlohmann::json &root);
};
