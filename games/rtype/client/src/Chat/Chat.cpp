/*
** Chat
** File description:
** Chat
*/

#include "Chat.hpp"
#include "Rect.hpp"
#include "Transform2D.hpp"
#include "../../../shared/protocol/Messages.hpp"
#include <algorithm>
#include <cmath>
#include <memory>

namespace {
    // Average glyph width of the font for its size (as in the menu), to wrap the lines.
    constexpr float GLYPH_WIDTH = 0.62f;

    // Above the HUD (4), under the pause screen (raised to 10 and more).
    constexpr int BOX_LAYER = 5;
    constexpr int TEXT_LAYER = 6;

    // The rows end this far above the input line (visuals.json "chat" gives the rest of the layout).
    constexpr float ROWS_GAP = 8.f;
    const char *const PROMPT = "> ";
    constexpr float MORE_Y_GAP = 26.f;   // the "more" line, above the box
    const char *const SERVER_NAME = "[SERVER]";
    const char *const CONSOLE_NAME = "[CONSOLE]";

    constexpr float CARET_PERIOD = 1.f;

    class Rgb {
    public:
        uint8_t r, g, b;
    };
    constexpr Rgb SERVER_COLOR{255, 140, 60};
    constexpr Rgb CONSOLE_COLOR{90, 220, 120};
    constexpr Rgb SELF_COLOR{255, 220, 60};    // like our block in the HUD
    constexpr Rgb OTHER_COLOR{120, 190, 255};
    constexpr Rgb TEXT_COLOR{225, 230, 240};
    constexpr Rgb HINT_COLOR{120, 150, 200};   // like the hints of the menus
    constexpr Rgb BOX_COLOR{5, 9, 26};
    constexpr Rgb INPUT_COLOR{20, 35, 80};

    void paint(Text *text, Rgb color)
    {
        text->r = color.r;
        text->g = color.g;
        text->b = color.b;
    }


    std::size_t charsFitting(float width, int size)
    {
        return static_cast<std::size_t>(width / (static_cast<float>(size) * GLYPH_WIDTH));
    }

    // Cuts a text in pieces of at most `first` then `next` characters, at a space when there is one.
    std::vector<std::string> wrap(const std::string &text, std::size_t first, std::size_t next)
    {
        std::vector<std::string> pieces;
        std::size_t start = 0;

        while (start < text.size()) {
            const std::size_t width = std::max<std::size_t>(pieces.empty() ? first : next, 1);

            if (text.size() - start <= width) {
                pieces.push_back(text.substr(start));
                break;
            }
            std::size_t cut = text.rfind(' ', start + width);
            if (cut == std::string::npos || cut <= start)
                cut = start + width;
            pieces.push_back(text.substr(start, cut - start));
            start = cut;
            while (start < text.size() && text[start] == ' ')
                start++;
        }
        return pieces;
    }
}

EntityHandle Chat::addText(Registry &registry, const std::string &content, float x, float y, int size)
{
    EntityHandle entity = registry.createEntity();
    auto text = std::make_unique<Text>(content, size, TEXT_LAYER);

    text->font = _font;
    registry.addComponent(entity, std::make_unique<Transform2D>(x, y));
    registry.addComponent(entity, std::move(text));
    _entities.push_back(entity);
    return entity;
}

void Chat::addRect(Registry &registry, float x, float y, float w, float h, uint8_t a)
{
    EntityHandle entity = registry.createEntity();
    auto rect = std::make_unique<Rect>(w, h, BOX_LAYER);
    const Rgb color = h == _look.inputH ? INPUT_COLOR : BOX_COLOR;

    rect->r = color.r;
    rect->g = color.g;
    rect->b = color.b;
    rect->a = a;
    registry.addComponent(entity, std::make_unique<Transform2D>(x, y));
    registry.addComponent(entity, std::move(rect));
    _entities.push_back(entity);
}

void Chat::open(Registry &registry)
{
    _typing = true;
    _draft.clear();
    _time = 0.f;
    render(registry);
}

void Chat::close(Registry &registry)
{
    _typing = false;
    _draft.clear();
    _scroll = 0;
    _shown = _look.showTime;
    render(registry);
}

void Chat::type(Registry &registry, const std::string &text)
{
    const std::size_t before = _draft.size();

    for (char c : text)
        if (rtype::protocol::isValidChatChar(c) && _draft.size() < rtype::protocol::MAX_CHAT_LENGTH)
            _draft.push_back(c);
    if (_draft.size() != before)
        render(registry);
}

void Chat::erase(Registry &registry)
{
    if (_draft.empty())
        return;
    _draft.pop_back();
    render(registry);
}

std::size_t Chat::maxScroll() const
{
    return _rows.size() > _look.maxRows ? _rows.size() - _look.maxRows : 0;
}

void Chat::scroll(Registry &registry, int rows)
{
    const std::size_t before = _scroll;

    if (rows > 0)
        _scroll = std::min(_scroll + static_cast<std::size_t>(rows), maxScroll());
    else
        _scroll -= std::min(_scroll, static_cast<std::size_t>(-rows));
    if (_scroll != before)
        render(registry);
}

std::optional<std::string> Chat::takeLine(Registry &registry)
{
    std::string line = _draft;

    // Only spaces: nothing to send.
    if (line.find_first_not_of(' ') == std::string::npos)
        line.clear();
    close(registry);
    if (line.empty())
        return std::nullopt;
    return line;
}

void Chat::update(Registry &registry, const rtype::client::ChatLog &log, float dt)
{
    bool changed = false;

    _time += dt;
    if (log.received() != _seen) {
        const std::size_t fresh = std::min(log.received() - _seen, log.lines().size());
        const std::size_t firstFresh = log.lines().size() - fresh;
        std::size_t freshRows = 0;
        std::size_t index = 0;

        _seen = log.received();
        _rows.clear();
        for (const rtype::client::ChatLog::Line &line : log.lines()) {
            const std::string name = line.console ? CONSOLE_NAME : line.fromServer() ? SERVER_NAME : line.username;
            const std::size_t prefix = name.size() + 2;   // "name: "
            const std::size_t width = charsFitting(_look.w - 2.f * _look.padding, _look.textSize);
            const std::vector<std::string> pieces = wrap(line.text, width > prefix ? width - prefix : 1, width);

            for (std::size_t i = 0; i < pieces.size(); i++)
                _rows.push_back(Row{i == 0 ? name : "", pieces[i], line.fromServer(),
                                    !line.username.empty() && line.username == _self, line.console});
            if (index++ >= firstFresh)
                freshRows += pieces.size();
        }
        // Scrolled up: the rows read stay in place, the new ones go under the box.
        if (_scroll > 0)
            _scroll = std::min(_scroll + freshRows, maxScroll());
        _shown = _look.showTime;
        changed = true;
    }
    if (!_typing && _shown > 0.f) {
        _shown -= dt;
        if (_shown <= 0.f)
            changed = true;
    }
    if (changed)
        render(registry);
    else
        applyAlpha(registry);
}

void Chat::clear(Registry &registry)
{
    _typing = false;
    _draft.clear();
    _rows.clear();
    _scroll = 0;
    _shown = 0.f;
    render(registry);
}

void Chat::render(Registry &registry)
{
    const float textX = _look.x + _look.padding;
    const float rowsBottom = _look.inputY - ROWS_GAP;

    for (EntityHandle entity : _entities)
        registry.destroyEntity(entity);
    _entities.clear();
    _fading.clear();
    _caret.reset();
    if (!_typing && _shown <= 0.f)
        return;
    const std::size_t count = std::min(_rows.size(), _look.maxRows);
    const std::size_t scroll = std::min(_scroll, maxScroll());
    const std::size_t first = _rows.size() - count - scroll;
    const float top = rowsBottom - static_cast<float>(count) * _look.rowH;

    if (_typing) {
        if (count > 0)
            addRect(registry, _look.x, top - _look.padding / 2.f, _look.w, rowsBottom - top + _look.padding / 2.f, _look.boxAlpha);
        addRect(registry, _look.x, _look.inputY, _look.w, _look.inputH, _look.inputAlpha);
        // Rows out of the box: how many, and the keys to reach them.
        if (first > 0 || scroll > 0) {
            const std::string more = "SCROLL: ARROWS, WHEEL    " + std::to_string(first) + " ABOVE    "
                                   + std::to_string(scroll) + " BELOW";

            paint(registry.getComponent<Text>(addText(registry, more, textX, top - MORE_Y_GAP, _look.textSize)), HINT_COLOR);
        }
    }
    for (std::size_t i = 0; i < count; i++) {
        const Row &row = _rows[first + i];
        const float y = top + static_cast<float>(i) * _look.rowH;
        float x = textX;

        if (!row.name.empty()) {
            const std::string name = row.name + ":";
            EntityHandle entity = addText(registry, name, x, y, _look.textSize);

            paint(registry.getComponent<Text>(entity), row.console ? CONSOLE_COLOR : row.server ? SERVER_COLOR
                                                     : row.self ? SELF_COLOR : OTHER_COLOR);
            _fading.push_back(entity);
            x += textWidth(name + " ");
        }
        EntityHandle entity = addText(registry, row.text, x, y, _look.textSize);

        paint(registry.getComponent<Text>(entity), row.console ? CONSOLE_COLOR : row.server ? SERVER_COLOR : TEXT_COLOR);
        _fading.push_back(entity);
    }
    if (_typing) {
        const float textY = _look.inputY + (_look.inputH - static_cast<float>(_look.textSize)) / 2.f;
        const std::size_t room = charsFitting(_look.w - 2.f * _look.padding, _look.textSize) - std::string(PROMPT).size() - 1;
        // A long line: its end, where the player types.
        const std::string shown = _draft.size() > room ? _draft.substr(_draft.size() - room) : _draft;
        const std::string input = PROMPT + shown;

        paint(registry.getComponent<Text>(addText(registry, input, textX, textY, _look.textSize)), SELF_COLOR);
        _caret = addText(registry, "_", textX + textWidth(input), textY, _look.textSize);
        paint(registry.getComponent<Text>(*_caret), SELF_COLOR);
    }
    applyAlpha(registry);
}

float Chat::textWidth(const std::string &text) const
{
    if (_measure)
        return _measure(_font, text, _look.textSize);
    return static_cast<float>(text.size()) * _look.textSize * GLYPH_WIDTH;
}

void Chat::applyAlpha(Registry &registry)
{
    // Always shown while typing, faded out in the last second otherwise.
    const float visible = _typing ? 1.f : std::clamp(_shown / _look.fadeTime, 0.f, 1.f);
    const uint8_t alpha = static_cast<uint8_t>(std::lround(255.f * visible));

    for (EntityHandle entity : _fading)
        if (Text *text = registry.getComponent<Text>(entity))
            text->a = alpha;
    if (_caret)
        if (Text *caret = registry.getComponent<Text>(*_caret))
            caret->a = std::fmod(_time, CARET_PERIOD) < CARET_PERIOD / 2.f ? 255 : 0;
}
