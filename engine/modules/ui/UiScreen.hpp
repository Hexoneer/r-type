/*
** R-Type
** File description:
** UiScreen
*/

#pragma once

#include <cstddef>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <vector>

/**
 * @brief Row of icons in a list column: one sprite per slot, faded past the filled ones
 * (the players of a room...).
 */
class UiIcons {
public:
    std::string sheet;        ///< Texture name of the sprite sheet.
    /// @{
    float x = 0.f, y = 0.f, w = 0.f, h = 0.f; ///< Area of the first frame in the sheet, in pixels.
    /// @}
    float rowStep = 0.f;      ///< Slot n takes the frame y + n * rowStep (a color per slot).
    std::size_t slots = 1;    ///< Number of slots.
    float spacing = 0.f;      ///< Pixels between two slots.
    float scale = 1.f;        ///< Scale of the sprites.
    uint8_t emptyAlpha = 50;  ///< Alpha of the slots past the filled ones.
};

/// @brief Column of a list widget.
class UiColumn {
public:
    float x = 0.f;                  ///< Horizontal position of the column.
    bool centered = false;          ///< The texts are centered on x.
    std::optional<UiIcons> icons;   ///< The cell gives the filled count instead of a text.
};

/**
 * @brief One element of a screen, as written in its file. A single struct for every type: each
 * type reads the fields it needs (see docs/ui.md).
 */
class UiWidget {
public:
    /// @brief Kind of widget (the "type" field of the file).
    enum class Type {
        Label,  ///< Text.
        Title,  ///< Big text drawn with the title layers of the theme.
        Rect,   ///< Plain colored rectangle.
        Panel,  ///< Framed rectangle.
        Button, ///< Text that sends its action when validated.
        Slider, ///< Number changed with Left / Right.
        Choice, ///< Value picked in a list with Left / Right.
        Field,  ///< Text typed by the player.
        List    ///< Rows of cells, set by the game.
    };
    /// @brief Horizontal alignment of a text on x.
    enum class Align {
        Left,   ///< x is the left edge.
        Center, ///< x is the middle.
        Right   ///< x is the right edge.
    };

    Type type = Type::Label;   ///< Kind of widget.
    std::string id;            ///< To change it from the game, and the name of its events.
    std::string text;          ///< Text shown.
    std::string action;        ///< Sent when a button (or field) is validated.
    std::string sound;         ///< "select" (default), "back" or "none" when validated.
    std::string color;         ///< A color name of the theme, or empty for the default.
    nlohmann::json rawColor;   ///< [r, g, b(, a)] instead of a name.
    /// @{
    float x = 0.f, y = 0.f, w = 0.f, h = 0.f; ///< Position and size, in screen pixels.
    /// @}
    int size = 26;             ///< Size of the text.
    Align align = Align::Left; ///< Alignment of the text on x.
    bool blink = false;        ///< The text blinks.
    bool hidden = false;       ///< Hidden until the game shows it (Ui::setVisible()).

    /// @name Focusable widgets
    /// Highlight bar from barX, barW wide (none: the cursor goes left of the text).
    /// @{
    std::optional<float> barX; ///< Left edge of the highlight bar.
    float barW = 0.f;          ///< Width of the highlight bar.
    /// @}

    /// @name Slider and choice
    /// The value is drawn right of the label.
    /// @{
    float valueX = 0.f;        ///< Horizontal position of the value.
    int min = 0, max = 100, step = 10; ///< Range of a slider and its step.
    std::string suffix;        ///< After the value of a slider ("%").
    std::vector<std::string> values; ///< Values of a choice.
    /// @}

    /// @name Field
    /// A rule next to the label, the box under it.
    /// @{
    std::string rule;          ///< Hint shown next to the label.
    bool password = false;     ///< The characters are hidden.
    std::size_t maxLength = 32; ///< Characters kept at most.
    /// @}

    /// @name List
    /// Rows of cells, set by the game.
    /// @{
    float rowSpacing = 48.f;   ///< Pixels between two rows.
    std::size_t visibleRows = 7; ///< Rows shown at once (the others scroll).
    std::vector<UiColumn> columns; ///< Columns of the rows.
    std::optional<float> scrollMarkX; ///< Horizontal position of the scroll marks.
    bool selectable = true;    ///< false: a table to read (no cursor), its rows can be highlighted.
    /// @}

    /// @brief Tells whether the widget can be selected (a visible button, slider, choice, field or selectable list).
    /// @return true for a selectable widget.
    bool focusable() const;
};

/**
 * @brief A screen of the game: its file (ui/&lt;name&gt;.json) lists its widgets from the back to the front.
 *
 *   "back": action sent by the Back key (empty: nothing), "overlay": drawn over the game (dimmed under it).
 */
class UiScreen {
public:
    std::string name;              ///< Name of the screen (Ui::show()).
    std::string back;              ///< Action sent by the Back key (empty: nothing).
    bool overlay = false;          ///< Drawn over the game, dimmed under it.
    std::vector<UiWidget> widgets; ///< Widgets, from the back to the front.

    /// @brief Reads a screen file.
    /// @param path Path of the file.
    /// @return The screen.
    /// @throws std::runtime_error Naming the file, the widget and the field.
    static UiScreen load(const std::string &path);
    /// @brief Reads a screen from JSON already parsed.
    /// @param root Content of a screen file.
    /// @return The screen.
    /// @throws std::runtime_error Naming the widget and the field.
    static UiScreen parse(const nlohmann::json &root);
};
