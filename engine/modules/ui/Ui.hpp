/*
** R-Type
** File description:
** Ui
*/

#pragma once

#include "UiScreen.hpp"
#include "UiTheme.hpp"
#include "ecs/Registry.hpp"
#include <functional>
#include <optional>
#include <utility>
#include <string>
#include <unordered_map>
#include <vector>

/// @brief A cell of a list row: a text, or the filled slots of an icon column.
class UiCell {
public:
    std::string text;    ///< Text of the cell.
    std::string color;   ///< A color of the theme; empty: the row's (selected, dim or text).
    int size = 0;        ///< Size of the text; 0: the size of the list.
    int icons = -1;      ///< Icon column: number of filled slots (-1: a text cell).

    /// @brief Builds an empty text cell.
    UiCell() = default;
    /// @brief Builds a text cell.
    /// @param text Text of the cell.
    /// @param color A color of the theme; empty for the row's.
    /// @param size Size of the text; 0 for the size of the list.
    UiCell(std::string text, std::string color = "", int size = 0) : text(std::move(text)), color(std::move(color)), size(size) {}
    /// @brief Builds a cell of an icon column.
    /// @param count Number of filled slots.
    /// @return The cell.
    static UiCell filled(int count)
    {
        UiCell cell;

        cell.icons = count;
        return cell;
    }
};

/// @brief A row of a list, set by the game.
class UiListItem {
public:
    std::vector<UiCell> cells;   ///< One per column.
    std::string action;          ///< Sent when validated (empty: the action of the list).
    bool dim = false;            ///< Grayed (a full room...).
    bool highlight = false;      ///< The bar without the cursor (our own score...).
    bool selectable = true;      ///< false: the cursor skips the row.
};

/// @brief What happened on the screen, for the game to act on (Ui::takeEvents()).
class UiEvent {
public:
    /// @brief Kind of event.
    enum class Kind {
        Action,   ///< A button, a field or a list row validated: action (the widget id if it has none).
        Change,   ///< A slider or a choice moved: value.
        Back,     ///< The Back key: action is the "back" of the screen.
    };
    Kind kind = Kind::Action; ///< Kind of event.
    std::string action;   ///< Action of the widget (or of the screen for Back).
    std::string id;       ///< Id of the widget.
    int item = -1;        ///< Row of a list, -1 for another widget.
    int value = 0;        ///< New value of a slider, index of a choice.
};

/**
 * @brief Screens described in JSON (UiScreen), drawn with the render components (Text, Rect, Sprite).
 *
 * The game shows a screen, fills what changes (texts, list rows, values) by widget id, and reads the
 * events. The ids are shared by every screen: a "status" label shows the same text on each. Keyboard
 * and gamepad go through the UiSystem (move, adjust, confirm, back, type).
 */
class Ui {
public:
    /// @brief Builds a Ui with no screen.
    /// @param theme Look of the screens.
    explicit Ui(UiTheme theme = {});

    /// @brief Replaces the theme.
    /// @param theme Look of the screens.
    void setTheme(UiTheme theme);
    /// @brief Adds a screen (replaces one of the same name).
    /// @param screen The screen.
    void addScreen(UiScreen screen);
    /// @brief Reads a screen file and adds it.
    /// @param path Path of the screen file.
    /// @throws std::runtime_error If the file is invalid.
    void loadScreen(const std::string &path);
    /// @brief Reads the theme.json of a folder and every other .json of it as a screen.
    /// @param folder Path of the folder.
    /// @throws std::runtime_error If a file is invalid.
    void loadFolder(const std::string &folder);
    /// @brief Tells whether a screen is known.
    /// @param name Name of the screen.
    /// @return true if it was added.
    bool hasScreen(const std::string &name) const;
    /// @brief Look of the screens.
    /// @return The theme.
    const UiTheme &theme() const { return _theme; }

    /// @brief Sets how to measure a text, for the right alignment and the cursor
    /// (default: from the glyph width of the theme).
    /// @param measure Returns the width of a text for a font and a size.
    void setMeasure(std::function<float(const std::string &font, const std::string &text, int size)> measure);

    /// @brief Replaces the current screen (the first focusable widget selected).
    /// @param name Name of the screen.
    /// @throws std::runtime_error For an unknown screen.
    void show(const std::string &name);
    /// @brief Hides the current screen.
    void hide();
    /// @brief Name of the current screen.
    /// @return The name, empty when hidden.
    const std::string &current() const { return _current; }
    /// @brief Tells whether a screen is shown.
    /// @return true if a screen is shown.
    bool shown() const { return !_current.empty(); }
    /// @brief Draws the screens over the game (dimmed under it), whatever their "overlay".
    /// @param overlay true to draw over the game.
    void setOverlay(bool overlay);

    /// @name Content by widget id
    /// @{

    /// @brief Replaces the text of a widget.
    /// @param id Id of the widget.
    /// @param text New text.
    void setText(const std::string &id, const std::string &text);
    /// @brief Shows or hides a widget.
    /// @param id Id of the widget.
    /// @param visible false to hide it.
    void setVisible(const std::string &id, bool visible);
    /// @brief Enables or grays out a widget.
    /// @param id Id of the widget.
    /// @param enabled false to gray it out (it can no longer be selected).
    void setEnabled(const std::string &id, bool enabled);
    /// @brief Sets the value of a slider.
    /// @param id Id of the slider.
    /// @param value New value.
    void setValue(const std::string &id, int value);
    /// @brief Value of a slider.
    /// @param id Id of the slider.
    /// @return The value.
    int value(const std::string &id) const;
    /// @brief Sets the values of a choice.
    /// @param id Id of the choice.
    /// @param values Values shown.
    /// @param index Index of the selected value.
    void setChoices(const std::string &id, std::vector<std::string> values, std::size_t index);
    /// @brief Selects a value of a choice.
    /// @param id Id of the choice.
    /// @param index Index of the value.
    void setChoice(const std::string &id, std::size_t index);
    /// @brief Selected value of a choice.
    /// @param id Id of the choice.
    /// @return Its index.
    std::size_t choice(const std::string &id) const;
    /// @brief Replaces the text of a field.
    /// @param id Id of the field.
    /// @param text New text.
    void setField(const std::string &id, const std::string &text);
    /// @brief Text typed in a field.
    /// @param id Id of the field.
    /// @return The text.
    const std::string &field(const std::string &id) const;
    /// @brief Sets the characters a field accepts (default: any printable one).
    /// @param id Id of the field.
    /// @param accept Returns true for an accepted character.
    void setFilter(const std::string &id, std::function<bool(char)> accept);
    /// @brief Sets the number of characters a field keeps at most (default: its "max_length").
    /// @param id Id of the field.
    /// @param length Maximum length.
    void setMaxLength(const std::string &id, std::size_t length);
    /// @brief Replaces the rows of a list.
    /// @param id Id of the list.
    /// @param items New rows.
    void setItems(const std::string &id, std::vector<UiListItem> items);
    /// @brief Rows of a list.
    /// @param id Id of the list.
    /// @return The rows.
    const std::vector<UiListItem> &items(const std::string &id) const;
    /// @}

    /// @name Selection
    /// @{

    /// @brief Selects a widget (or a row of a list).
    /// @param id Id of the widget (or its action when it has no id).
    /// @param item Row of a list, -1 for any.
    /// @return false if no selectable widget of the current screen matches.
    bool focus(const std::string &id, int item = -1);
    /// @brief Id of the selected widget.
    /// @return The id (its action when it has none), empty if nothing is selected.
    std::string focusedId() const;
    /// @brief Row selected in a list.
    /// @return The row, -1 if the selected widget is not a list.
    int focusedItem() const;
    /// @brief Number of widgets (and list rows) that can be selected.
    /// @return The count.
    std::size_t focusCount() const { return _focus.size(); }
    /// @brief Tells whether a field is selected: the letters are typed, not actions.
    /// @return true while a field is selected.
    bool editing() const;
    /// @}

    /// @name Input (called by the UiSystem)
    /// @{

    /// @brief Moves the selection to the next or previous widget, wrapping around.
    /// @param direction Positive: next (down), negative: previous (up).
    void move(int direction);
    /// @brief Changes the selected slider or choice.
    /// @param direction Negative: left (lower), positive: right (higher).
    void adjust(int direction);
    /// @brief Validates the selected widget.
    void confirm();
    /// @brief Sends the "back" of the screen.
    void back();
    /// @brief Types characters in the selected field.
    /// @param text Characters typed.
    void type(const std::string &text);
    /// @brief Erases the last character of the selected field.
    void erase();
    /// @}

    /// @brief Takes the events since the last call.
    /// @return The events, oldest first.
    std::vector<UiEvent> takeEvents();
    /// @brief Adds a function told every event as it happens (the scripts), whoever takes them.
    /// @param listener Function to call.
    void addListener(std::function<void(const UiEvent &)> listener);
    /// @brief Takes the sounds asked since the last call.
    /// @return Names of the sounds.
    std::vector<std::string> takeSounds();
    /// @brief Asks a sound, played by the UiSystem.
    /// @param name Name of the sound.
    void playSound(const std::string &name);

    /// @brief Draws the screen again if something changed.
    /// @param registry ECS world receiving the Text, Rect and Sprite entities.
    void refresh(Registry &registry);
    /// @brief refresh() and the animations (cursor, blinking labels).
    /// @param registry ECS world receiving the entities.
    /// @param dt Seconds since the last update.
    void update(Registry &registry, float dt);

private:
    class State {
    public:
        std::optional<std::string> text;
        std::optional<bool> visible;
        bool enabled = true;
        int value = 0;
        std::vector<std::string> values;
        std::size_t choice = 0;
        std::string field;
        std::function<bool(char)> filter;
        std::optional<std::size_t> maxLength;
        std::vector<UiListItem> items;
        std::size_t scroll = 0;
    };
    using Focus = std::pair<std::size_t, int>; ///< widget index, item row (-1 = the widget itself).

    const UiScreen *screen() const;
    State &state(const std::string &id);
    const State *findState(const std::string &id) const;
    bool visible(const UiWidget &widget) const;
    bool enabled(const UiWidget &widget) const;
    std::string textOf(const UiWidget &widget) const;
    const UiWidget *focused() const;
    void rebuildFocus();
    void sound(const std::string &kind);
    float measure(const std::string &text, int size) const;

    void render(Registry &registry);
    void clear(Registry &registry);
    EntityHandle addText(Registry &registry, const std::string &text, float x, float y, int size, UiWidget::Align align,
                         UiColor color, int layer);
    void addRect(Registry &registry, float x, float y, float w, float h, UiColor color, int layer);
    void addCursor(Registry &registry, float x, float y);
    void addBar(Registry &registry, const UiWidget &widget, float y, int size, bool cursor, float textLeft);
    UiColor colorOf(const UiWidget &widget, const std::string &fallback) const;
    void renderWidget(Registry &registry, std::size_t index);
    void renderList(Registry &registry, std::size_t index);
    bool selected(std::size_t widget, int item = -1) const;

    UiTheme _theme;
    std::unordered_map<std::string, UiScreen> _screens;
    std::unordered_map<std::string, State> _states;
    std::function<float(const std::string &, const std::string &, int)> _measure;
    std::string _current;
    bool _overlay = false;
    std::vector<Focus> _focus;
    std::size_t _selected = 0;
    bool _dirty = true;
    int _layer = 0;

    std::vector<EntityHandle> _entities;
    std::optional<EntityHandle> _cursor;
    float _cursorY = 0.f;
    std::vector<EntityHandle> _blinking;
    float _time = 0.f;

    std::vector<UiEvent> _events;
    std::vector<std::function<void(const UiEvent &)>> _listeners;
    void emit(UiEvent event);
    std::vector<std::string> _sounds;
};
