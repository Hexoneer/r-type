/*
** R-Type
** File description:
** Ui
*/

#include "Ui.hpp"
#include "Rect.hpp"
#include "Sprite.hpp"
#include "Text.hpp"
#include "Transform2D.hpp"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <memory>
#include <stdexcept>

namespace {
    // Layers from the base of the screen: panels, highlight bars and frames, texts, titles.
    constexpr int PANEL_LAYER = 0;
    constexpr int BAR_LAYER = 1;
    constexpr int CONTENT_LAYER = 2;
    constexpr int TITLE_LAYER = 3;

    constexpr float CURSOR_BAR_OFFSET = 6.f;   // from the left of the highlight bar
    constexpr float SEGMENT_W = 18.f;
    constexpr float SEGMENT_H = 24.f;
    constexpr float SEGMENT_GAP = 4.f;
    constexpr float FIELD_TEXT_X = 16.f;
    const std::vector<UiListItem> NO_ITEMS;
    const std::string NO_TEXT;
}

Ui::Ui(UiTheme theme) : _theme(std::move(theme))
{
}

void Ui::setTheme(UiTheme theme)
{
    _theme = std::move(theme);
    _dirty = true;
}

void Ui::loadFolder(const std::string &folder)
{
    const std::filesystem::path dir(folder);

    if (!std::filesystem::is_directory(dir))
        throw std::runtime_error(folder + ": no UI folder");
    setTheme(UiTheme::load((dir / "theme.json").string()));
    for (const std::filesystem::directory_entry &entry : std::filesystem::directory_iterator(dir))
        if (entry.path().extension() == ".json" && entry.path().filename() != "theme.json")
            loadScreen(entry.path().string());
}

void Ui::addScreen(UiScreen screen)
{
    std::string name = screen.name;

    _screens[name] = std::move(screen);
    if (name == _current) {
        rebuildFocus();
        _dirty = true;
    }
}

void Ui::loadScreen(const std::string &path)
{
    addScreen(UiScreen::load(path));
}

bool Ui::hasScreen(const std::string &name) const
{
    return _screens.count(name) != 0;
}

void Ui::setMeasure(std::function<float(const std::string &, const std::string &, int)> measure)
{
    _measure = std::move(measure);
}

void Ui::show(const std::string &name)
{
    auto it = _screens.find(name);

    if (it == _screens.end())
        throw std::runtime_error("unknown UI screen \"" + name + "\"");
    _current = name;
    _overlay = it->second.overlay;
    // A new screen: nothing of the selection of the previous one is kept.
    _focus.clear();
    _selected = 0;
    rebuildFocus();
    _dirty = true;
}

void Ui::hide()
{
    _current.clear();
    _focus.clear();
    _selected = 0;
    _dirty = true;
}

void Ui::setOverlay(bool overlay)
{
    if (_overlay != overlay)
        _dirty = true;
    _overlay = overlay;
}

const UiScreen *Ui::screen() const
{
    auto it = _screens.find(_current);

    return it == _screens.end() ? nullptr : &it->second;
}

Ui::State &Ui::state(const std::string &id)
{
    return _states[id];
}

const Ui::State *Ui::findState(const std::string &id) const
{
    auto it = _states.find(id);

    return it == _states.end() ? nullptr : &it->second;
}

void Ui::setText(const std::string &id, const std::string &text)
{
    State &s = state(id);

    if (s.text && *s.text == text)
        return;
    s.text = text;
    _dirty = true;
}

void Ui::setVisible(const std::string &id, bool visible)
{
    State &s = state(id);

    if (s.visible && *s.visible == visible)
        return;
    s.visible = visible;
    rebuildFocus();
    _dirty = true;
}

void Ui::setEnabled(const std::string &id, bool enabled)
{
    State &s = state(id);

    if (s.enabled == enabled)
        return;
    s.enabled = enabled;
    _dirty = true;
}

void Ui::setValue(const std::string &id, int value)
{
    State &s = state(id);

    if (s.value == value)
        return;
    s.value = value;
    _dirty = true;
}

int Ui::value(const std::string &id) const
{
    const State *s = findState(id);

    return s ? s->value : 0;
}

void Ui::setChoices(const std::string &id, std::vector<std::string> values, std::size_t index)
{
    State &s = state(id);

    s.values = std::move(values);
    s.choice = s.values.empty() ? 0 : std::min(index, s.values.size() - 1);
    _dirty = true;
}

void Ui::setChoice(const std::string &id, std::size_t index)
{
    State &s = state(id);

    if (s.choice == index)
        return;
    s.choice = index;
    _dirty = true;
}

std::size_t Ui::choice(const std::string &id) const
{
    const State *s = findState(id);

    return s ? s->choice : 0;
}

void Ui::setField(const std::string &id, const std::string &text)
{
    State &s = state(id);

    if (s.field == text)
        return;
    s.field = text;
    _dirty = true;
}

const std::string &Ui::field(const std::string &id) const
{
    const State *s = findState(id);

    return s ? s->field : NO_TEXT;
}

void Ui::setFilter(const std::string &id, std::function<bool(char)> accept)
{
    state(id).filter = std::move(accept);
}

void Ui::setMaxLength(const std::string &id, std::size_t length)
{
    state(id).maxLength = length;
}

void Ui::setItems(const std::string &id, std::vector<UiListItem> items)
{
    // The selection stays on the same row index, or the last one.
    const std::string focusId = focusedId();
    const int focusItem = focusedItem();

    state(id).items = std::move(items);
    rebuildFocus();
    if (focusId == id && focusItem >= 0) {
        const int last = static_cast<int>(state(id).items.size()) - 1;

        if (!focus(id, std::min(focusItem, last)))
            _selected = std::min(_selected, _focus.empty() ? 0 : _focus.size() - 1);
    } else if (!focusId.empty()) {
        focus(focusId, focusItem);
    }
    _dirty = true;
}

const std::vector<UiListItem> &Ui::items(const std::string &id) const
{
    const State *s = findState(id);

    return s ? s->items : NO_ITEMS;
}

bool Ui::visible(const UiWidget &widget) const
{
    const State *s = widget.id.empty() ? nullptr : findState(widget.id);

    return s && s->visible ? *s->visible : !widget.hidden;
}

bool Ui::enabled(const UiWidget &widget) const
{
    const State *s = widget.id.empty() ? nullptr : findState(widget.id);

    return !s || s->enabled;
}

std::string Ui::textOf(const UiWidget &widget) const
{
    const State *s = widget.id.empty() ? nullptr : findState(widget.id);

    return s && s->text ? *s->text : widget.text;
}

void Ui::rebuildFocus()
{
    // The focus survives by widget and row while the list of focusable things changes.
    std::optional<Focus> before;

    if (_selected < _focus.size())
        before = _focus[_selected];
    _focus.clear();
    const UiScreen *current = screen();

    if (!current)
        return;
    for (std::size_t i = 0; i < current->widgets.size(); ++i) {
        const UiWidget &widget = current->widgets[i];
        UiWidget shown = widget;

        shown.hidden = !visible(widget);
        if (!shown.focusable())
            continue;
        if (widget.type != UiWidget::Type::List) {
            _focus.push_back({i, -1});
            continue;
        }
        const std::vector<UiListItem> &rows = items(widget.id);

        for (std::size_t row = 0; row < rows.size(); ++row)
            if (rows[row].selectable)
                _focus.push_back({i, static_cast<int>(row)});
    }
    if (before) {
        for (std::size_t i = 0; i < _focus.size(); ++i)
            if (_focus[i].first == before->first && _focus[i].second == before->second)
                _selected = i;
    }
    if (_selected >= _focus.size())
        _selected = _focus.empty() ? 0 : _focus.size() - 1;
}

bool Ui::focus(const std::string &id, int item)
{
    const UiScreen *current = screen();

    if (!current)
        return false;
    for (std::size_t i = 0; i < _focus.size(); ++i) {
        const UiWidget &widget = current->widgets[_focus[i].first];

        if ((widget.id == id || (widget.id.empty() && widget.action == id)) && (item < 0 || _focus[i].second == item)) {
            if (_selected != i)
                _dirty = true;
            _selected = i;
            return true;
        }
    }
    return false;
}

const UiWidget *Ui::focused() const
{
    const UiScreen *current = screen();

    if (!current || _selected >= _focus.size())
        return nullptr;
    return &current->widgets[_focus[_selected].first];
}

std::string Ui::focusedId() const
{
    const UiWidget *widget = focused();

    if (!widget)
        return "";
    return widget->id.empty() ? widget->action : widget->id;
}

int Ui::focusedItem() const
{
    return _selected < _focus.size() ? _focus[_selected].second : -1;
}

bool Ui::editing() const
{
    const UiWidget *widget = focused();

    return widget && widget->type == UiWidget::Type::Field;
}

bool Ui::selected(std::size_t widget, int item) const
{
    return _selected < _focus.size() && _focus[_selected].first == widget && _focus[_selected].second == item;
}

void Ui::sound(const std::string &kind)
{
    const std::string &name = kind == "back" ? _theme.backSound : kind == "move" ? _theme.moveSound
                            : kind == "select" ? _theme.selectSound : NO_TEXT;

    if (!name.empty())
        _sounds.push_back(name);
}

void Ui::playSound(const std::string &name)
{
    if (!name.empty())
        _sounds.push_back(name);
}

void Ui::move(int direction)
{
    if (_focus.empty() || direction == 0)
        return;
    const std::size_t count = _focus.size();

    _selected = direction > 0 ? (_selected + 1) % count : (_selected + count - 1) % count;
    if (count > 1)
        sound("move");
    _dirty = true;
}

void Ui::adjust(int direction)
{
    const UiWidget *widget = focused();

    if (!widget || direction == 0 || !enabled(*widget))
        return;
    State &s = state(widget->id);

    if (widget->type == UiWidget::Type::Slider) {
        const int value = std::clamp(s.value + (direction > 0 ? widget->step : -widget->step), widget->min, widget->max);

        if (value == s.value)
            return;
        s.value = value;
        emit({UiEvent::Kind::Change, "", widget->id, -1, value});
    } else if (widget->type == UiWidget::Type::Choice) {
        const std::vector<std::string> &values = s.values.empty() ? widget->values : s.values;

        if (values.size() < 2)
            return;
        // Two values: both keys switch them; more: no wrap.
        std::size_t next = s.choice;

        if (values.size() == 2)
            next = 1 - std::min<std::size_t>(s.choice, 1);
        else if (direction > 0 && s.choice + 1 < values.size())
            next = s.choice + 1;
        else if (direction < 0 && s.choice > 0)
            next = s.choice - 1;
        if (next == s.choice)
            return;
        s.choice = next;
        emit({UiEvent::Kind::Change, "", widget->id, -1, static_cast<int>(next)});
    } else {
        return;
    }
    sound("move");
    _dirty = true;
}

void Ui::confirm()
{
    const UiWidget *widget = focused();

    if (!widget)
        return;
    const int item = focusedItem();

    switch (widget->type) {
        case UiWidget::Type::Choice:
            adjust(1);
            return;
        case UiWidget::Type::Slider:
            return;
        case UiWidget::Type::Field:
            // A field without action goes to the next widget.
            if (widget->action.empty()) {
                move(1);
                return;
            }
            break;
        default:
            break;
    }
    std::string action = widget->action.empty() ? widget->id : widget->action;

    if (widget->type == UiWidget::Type::List && item >= 0) {
        const std::vector<UiListItem> &rows = items(widget->id);

        if (static_cast<std::size_t>(item) < rows.size() && !rows[item].action.empty())
            action = rows[item].action;
    }
    if (widget->sound != "none")
        sound(widget->sound);
    emit({UiEvent::Kind::Action, action, widget->id, item, 0});
}

void Ui::back()
{
    const UiScreen *current = screen();

    if (!current || current->back.empty())
        return;
    emit({UiEvent::Kind::Back, current->back, "", -1, 0});
}

void Ui::type(const std::string &text)
{
    const UiWidget *widget = focused();

    if (!widget || widget->type != UiWidget::Type::Field || text.empty())
        return;
    State &s = state(widget->id);
    const std::size_t before = s.field.size();

    for (char c : text) {
        const bool accepted = s.filter ? s.filter(c) : std::isprint(static_cast<unsigned char>(c)) != 0;

        if (s.field.size() < s.maxLength.value_or(widget->maxLength) && accepted)
            s.field.push_back(c);
    }
    if (s.field.size() != before) {
        emit({UiEvent::Kind::Change, "", widget->id, -1, static_cast<int>(s.field.size())});
        _dirty = true;
    }
}

void Ui::erase()
{
    const UiWidget *widget = focused();

    if (!widget || widget->type != UiWidget::Type::Field)
        return;
    State &s = state(widget->id);

    if (s.field.empty())
        return;
    s.field.pop_back();
    emit({UiEvent::Kind::Change, "", widget->id, -1, static_cast<int>(s.field.size())});
    _dirty = true;
}

void Ui::addListener(std::function<void(const UiEvent &)> listener)
{
    _listeners.push_back(std::move(listener));
}

void Ui::emit(UiEvent event)
{
    for (const auto &listener : _listeners)
        listener(event);
    _events.push_back(std::move(event));
}

std::vector<UiEvent> Ui::takeEvents()
{
    std::vector<UiEvent> events = std::move(_events);

    _events.clear();
    return events;
}

std::vector<std::string> Ui::takeSounds()
{
    std::vector<std::string> sounds = std::move(_sounds);

    _sounds.clear();
    return sounds;
}

float Ui::measure(const std::string &text, int size) const
{
    if (_measure)
        return _measure(_theme.font, text, size);
    return static_cast<float>(text.size()) * static_cast<float>(size) * _theme.glyphWidth;
}

void Ui::refresh(Registry &registry)
{
    if (_dirty)
        render(registry);
}

void Ui::update(Registry &registry, float dt)
{
    refresh(registry);
    _time += dt;
    if (_cursor) {
        if (auto *transform = registry.getComponent<Transform2D>(*_cursor))
            transform->y = std::floor(_cursorY + std::sin(_time * _theme.cursor.speed) * _theme.cursor.amplitude);
    }
    for (EntityHandle entity : _blinking) {
        if (auto *text = registry.getComponent<Text>(entity))
            text->a = static_cast<uint8_t>(155.f + 100.f * std::fabs(std::sin(_time * _theme.blinkSpeed)));
    }
}

void Ui::clear(Registry &registry)
{
    for (EntityHandle entity : _entities)
        registry.destroyEntity(entity);
    _entities.clear();
    _blinking.clear();
    _cursor.reset();
}

EntityHandle Ui::addText(Registry &registry, const std::string &content, float x, float y, int size, UiWidget::Align align,
                         UiColor color, int layer)
{
    EntityHandle entity = registry.createEntity();
    auto text = std::make_unique<Text>(content, size, _layer + layer);

    text->font = _theme.font;
    text->r = color.r;
    text->g = color.g;
    text->b = color.b;
    text->a = color.a;
    if (align == UiWidget::Align::Center)
        text->align = Text::Align::Center;
    else if (align == UiWidget::Align::Right)
        x -= measure(content, size);
    registry.addComponent(entity, std::make_unique<Transform2D>(x, y));
    registry.addComponent(entity, std::move(text));
    _entities.push_back(entity);
    return entity;
}

void Ui::addRect(Registry &registry, float x, float y, float w, float h, UiColor color, int layer)
{
    if (w <= 0.f || h <= 0.f)
        return;
    EntityHandle entity = registry.createEntity();
    auto rect = std::make_unique<Rect>(w, h, _layer + layer);

    rect->r = color.r;
    rect->g = color.g;
    rect->b = color.b;
    rect->a = color.a;
    registry.addComponent(entity, std::make_unique<Transform2D>(x, y));
    registry.addComponent(entity, std::move(rect));
    _entities.push_back(entity);
}

void Ui::addCursor(Registry &registry, float x, float y)
{
    const UiTheme::Cursor &c = _theme.cursor;

    if (c.sheet.empty())
        return;
    EntityHandle entity = registry.createEntity();

    registry.addComponent(entity, std::make_unique<Transform2D>(x, y, c.scale, c.scale));
    registry.addComponent(entity, std::make_unique<Sprite>(c.sheet, c.x, c.y, c.w, c.h, _layer + CONTENT_LAYER));
    _entities.push_back(entity);
    _cursor = entity;
    _cursorY = y;
}

// The highlight of the selected widget: a bar under it and the cursor at its left, or only the cursor left of its text.
void Ui::addBar(Registry &registry, const UiWidget &widget, float y, int size, bool cursor, float textLeft)
{
    const float pad = _theme.barPadding;
    const float cursorY = y + (static_cast<float>(size) - _theme.cursor.h * _theme.cursor.scale) / 2.f;

    if (widget.barX) {
        addRect(registry, *widget.barX, y - pad, widget.barW, static_cast<float>(size) + 2.f * pad, _theme.color("highlight"), BAR_LAYER);
        if (cursor)
            addCursor(registry, *widget.barX + CURSOR_BAR_OFFSET, cursorY);
    } else if (cursor) {
        addCursor(registry, textLeft - _theme.cursor.gap, cursorY);
    }
}

UiColor Ui::colorOf(const UiWidget &widget, const std::string &fallback) const
{
    if (!widget.rawColor.is_null())
        return _theme.colorValue(widget.rawColor);
    if (!widget.color.empty())
        return _theme.color(widget.color);
    return _theme.colors.count(fallback) ? _theme.color(fallback) : _theme.color("text");
}

void Ui::render(Registry &registry)
{
    clear(registry);
    _dirty = false;
    const UiScreen *current = screen();

    if (!current)
        return;
    _layer = _overlay ? _theme.overlayLayer : 0;
    if (_overlay) {
        UiColor dim{0, 0, 0, _theme.overlayDim};

        addRect(registry, 0.f, 0.f, _theme.screenWidth, _theme.screenHeight, dim, -1);
    }
    for (std::size_t i = 0; i < current->widgets.size(); ++i)
        if (visible(current->widgets[i]))
            renderWidget(registry, i);
}

void Ui::renderWidget(Registry &registry, std::size_t index)
{
    const UiWidget &w = screen()->widgets[index];
    const bool isSelected = selected(index);
    const bool isEnabled = enabled(w);
    const std::string text = textOf(w);
    const UiColor normal = isEnabled ? colorOf(w, "text") : _theme.color("dim");
    const UiColor highlight = _theme.color("selected");

    switch (w.type) {
        case UiWidget::Type::Label: {
            if (text.empty())
                break;
            EntityHandle label = addText(registry, text, w.x, w.y, w.size, w.align, normal, CONTENT_LAYER);

            if (w.blink)
                _blinking.push_back(label);
            break;
        }
        case UiWidget::Type::Title: {
            // Copies of the text in flat colors, shifted, from the back to the front.
            const float x = w.x > 0.f ? w.x : _theme.screenWidth / 2.f;
            int layer = TITLE_LAYER;

            if (_theme.titleLayers.empty())
                addText(registry, text, x, w.y, w.size, UiWidget::Align::Center, normal, layer);
            for (const UiTheme::TitleLayer &copy : _theme.titleLayers) {
                const float shift = std::round(copy.shift * static_cast<float>(w.size));

                addText(registry, text, x + shift, w.y + shift, w.size, UiWidget::Align::Center, copy.color, layer++);
            }
            break;
        }
        case UiWidget::Type::Rect:
            addRect(registry, w.x, w.y, w.w, w.h, colorOf(w, "frame"), PANEL_LAYER);
            break;
        case UiWidget::Type::Panel: {
            const float b = _theme.border;
            const UiColor frame = _theme.color("frame");

            addRect(registry, w.x, w.y, w.w, w.h, colorOf(w, "panel"), PANEL_LAYER);
            addRect(registry, w.x, w.y, w.w, b, frame, BAR_LAYER);
            addRect(registry, w.x, w.y + w.h - b, w.w, b, frame, BAR_LAYER);
            addRect(registry, w.x, w.y, b, w.h, frame, BAR_LAYER);
            addRect(registry, w.x + w.w - b, w.y, b, w.h, frame, BAR_LAYER);
            break;
        }
        case UiWidget::Type::Button: {
            const float width = measure(text, w.size);
            const float left = w.align == UiWidget::Align::Center ? w.x - width / 2.f
                             : w.align == UiWidget::Align::Right ? w.x - width : w.x;

            addText(registry, text, w.x, w.y, w.size, w.align, isSelected ? highlight : normal, CONTENT_LAYER);
            if (isSelected)
                addBar(registry, w, w.y, w.size, true, left);
            break;
        }
        case UiWidget::Type::Slider: {
            const int value = std::clamp(this->value(w.id), w.min, w.max);
            const int segments = (w.max - w.min) / w.step;
            const int lit = (value - w.min) / w.step;
            const UiColor on = _theme.colors.count("on") ? _theme.color("on") : highlight;
            const UiColor off = _theme.colors.count("off") ? _theme.color("off") : _theme.color("dim");

            if (isSelected)
                addBar(registry, w, w.y, w.size, true, w.x);
            addText(registry, text, w.x, w.y, w.size, UiWidget::Align::Left, isSelected ? highlight : normal, CONTENT_LAYER);
            for (int i = 0; i < segments; ++i)
                addRect(registry, w.valueX + static_cast<float>(i) * (SEGMENT_W + SEGMENT_GAP), w.y + 1.f, SEGMENT_W, SEGMENT_H,
                        i < lit ? on : off, CONTENT_LAYER);
            addText(registry, std::to_string(value) + w.suffix, w.valueX + static_cast<float>(segments) * (SEGMENT_W + SEGMENT_GAP) + 12.f,
                    w.y + 1.f, w.size - 4, UiWidget::Align::Left, colorOf(w, "text"), CONTENT_LAYER);
            break;
        }
        case UiWidget::Type::Choice: {
            const State *s = findState(w.id);
            const std::vector<std::string> &values = s && !s->values.empty() ? s->values : w.values;
            std::string shown = values.empty() ? "-" : values[std::min(s ? s->choice : 0, values.size() - 1)];

            if (isSelected)
                addBar(registry, w, w.y, w.size, true, w.x);
            addText(registry, text, w.x, w.y, w.size, UiWidget::Align::Left, isSelected ? highlight : colorOf(w, "text"), CONTENT_LAYER);
            // Arrows on the selected value: left / right change it.
            if (isSelected && isEnabled && values.size() > 1)
                shown = "<  " + shown + "  >";
            addText(registry, shown, w.valueX, w.y, w.size, UiWidget::Align::Left,
                    !isEnabled ? _theme.color("dim") : isSelected ? highlight : colorOf(w, "text"), CONTENT_LAYER);
            break;
        }
        case UiWidget::Type::Field: {
            // Label and rule above a box; the box is a fill over an underline, lit when selected.
            const int labelSize = std::max(1, w.size - 8);
            const float boxY = w.y + static_cast<float>(labelSize) + 8.f;
            const float b = _theme.border;
            const std::string &value = field(w.id);
            std::string shown = w.password ? std::string(value.size(), '*') : value;

            addText(registry, text, w.x, w.y, labelSize, UiWidget::Align::Left, isSelected ? highlight : colorOf(w, "hint"), CONTENT_LAYER);
            if (!w.rule.empty())
                addText(registry, w.rule, w.valueX, w.y + 3.f, std::max(1, labelSize - 4), UiWidget::Align::Left, _theme.color("dim"), CONTENT_LAYER);
            addRect(registry, w.x, boxY, w.w, w.h - b, _theme.colors.count("field") ? _theme.color("field") : _theme.color("panel"), BAR_LAYER);
            addRect(registry, w.x, boxY + w.h - b, w.w, b, isSelected ? highlight : _theme.color("frame"), BAR_LAYER);
            // The underscore shows where the next character goes.
            if (isSelected)
                shown += "_";
            if (!shown.empty())
                addText(registry, shown, w.x + FIELD_TEXT_X, boxY + (w.h - static_cast<float>(w.size)) / 2.f, w.size,
                        UiWidget::Align::Left, colorOf(w, "text"), CONTENT_LAYER);
            break;
        }
        case UiWidget::Type::List:
            renderList(registry, index);
            break;
    }
}

void Ui::renderList(Registry &registry, std::size_t index)
{
    const UiWidget &w = screen()->widgets[index];
    State &s = state(w.id);
    const std::vector<UiListItem> &rows = s.items;
    const int item = _selected < _focus.size() && _focus[_selected].first == index ? _focus[_selected].second : -1;

    // Scroll just enough to keep the selected row on screen.
    if (item >= 0) {
        const std::size_t row = static_cast<std::size_t>(item);

        if (row < s.scroll)
            s.scroll = row;
        else if (row >= s.scroll + w.visibleRows)
            s.scroll = row - w.visibleRows + 1;
    }
    s.scroll = std::min(s.scroll, rows.size() > w.visibleRows ? rows.size() - w.visibleRows : 0);
    const std::size_t first = s.scroll;
    const std::size_t last = std::min(rows.size(), first + w.visibleRows);
    const UiColor hint = colorOf(w, "hint");

    if (w.scrollMarkX && first > 0)
        addText(registry, "^", *w.scrollMarkX, w.y, w.size, UiWidget::Align::Left, hint, CONTENT_LAYER);
    if (w.scrollMarkX && last < rows.size())
        addText(registry, "v", *w.scrollMarkX, w.y + w.rowSpacing * static_cast<float>(w.visibleRows - 1), w.size,
                UiWidget::Align::Left, hint, CONTENT_LAYER);

    for (std::size_t r = first; r < last; ++r) {
        const UiListItem &row = rows[r];
        const float y = w.y + static_cast<float>(r - first) * w.rowSpacing;
        const bool rowSelected = item == static_cast<int>(r);
        const UiColor rowColor = rowSelected ? _theme.color("selected") : row.dim ? _theme.color("dim") : _theme.color("text");

        if (rowSelected || row.highlight) {
            const float height = std::min(static_cast<float>(w.size) + 2.f * _theme.barPadding, w.rowSpacing);
            const float barY = y + (static_cast<float>(w.size) - height) / 2.f;

            if (w.barX)
                addRect(registry, *w.barX, barY, w.barW, height, _theme.color("highlight"), BAR_LAYER);
            if (rowSelected && w.barX)
                addCursor(registry, *w.barX + CURSOR_BAR_OFFSET, y + (static_cast<float>(w.size) - _theme.cursor.h * _theme.cursor.scale) / 2.f);
        }
        for (std::size_t c = 0; c < row.cells.size() && c < w.columns.size(); ++c) {
            const UiCell &cell = row.cells[c];
            const UiColumn &column = w.columns[c];

            if (column.icons && cell.icons >= 0) {
                const UiIcons &icons = *column.icons;

                for (std::size_t slot = 0; slot < icons.slots; ++slot) {
                    EntityHandle entity = registry.createEntity();
                    auto sprite = std::make_unique<Sprite>(icons.sheet, icons.x, icons.y + icons.rowStep * static_cast<float>(slot),
                                                           icons.w, icons.h, _layer + CONTENT_LAYER);

                    sprite->a = static_cast<int>(slot) < cell.icons ? 255 : icons.emptyAlpha;
                    registry.addComponent(entity, std::make_unique<Transform2D>(column.x + icons.spacing * static_cast<float>(slot), y - 1.f,
                                                                                icons.scale, icons.scale));
                    registry.addComponent(entity, std::move(sprite));
                    _entities.push_back(entity);
                }
                continue;
            }
            if (cell.text.empty())
                continue;
            const int size = cell.size > 0 ? cell.size : w.size;
            // A smaller text stays in the middle of the row.
            const float dy = std::round(static_cast<float>(w.size - size) / 2.f);

            addText(registry, cell.text, column.x, y + dy, size, column.centered ? UiWidget::Align::Center : UiWidget::Align::Left,
                    cell.color.empty() ? rowColor : _theme.color(cell.color), CONTENT_LAYER);
        }
    }
}
