/*
** Chat
** File description:
** Chat
*/

#ifndef CHAT_HPP_
#define CHAT_HPP_

#include "../Visuals/Visuals.hpp"
#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <vector>
#include "Registry.hpp"
#include "Text.hpp"
#include "../network/ChatLog.hpp"

/**
 * @brief Chat box at the bottom left of the game: the last lines of the room, shown a
 * few seconds after a new one then faded out, and the line being typed.
 *
 * Fed with the ChatLog of the ClientNetSystem, driven by the ChatSystem.
 */
class Chat {
    public:
        /// @brief Builds a closed, empty chat box.
        Chat() = default;
        ~Chat() = default;

        /// @brief Tells whether a line is being typed.
        /// @return true while the input is open.
        bool typing() const { return _typing; }
        /// @brief Opens the input line.
        /// @param registry ECS world of the client.
        void open(Registry &registry);
        /// @brief Closes the line being typed, without sending it.
        /// @param registry ECS world of the client.
        void close(Registry &registry);
        /// @brief Adds the characters allowed in a chat line.
        /// @param registry ECS world of the client.
        /// @param text Characters typed.
        void type(Registry &registry, const std::string &text);
        /// @brief Removes the last character typed.
        /// @param registry ECS world of the client.
        void erase(Registry &registry);
        /// @brief Scrolls the rows while typing.
        /// @param registry ECS world of the client.
        /// @param rows Positive: older rows; negative: newer ones.
        void scroll(Registry &registry, int rows);
        /// @brief Line typed by the player, once (closes the input).
        /// @param registry ECS world of the client.
        /// @return The line, or nullopt if none was validated.
        std::optional<std::string> takeLine(Registry &registry);
        /// @brief Sets our name, shown in another color in the lines.
        /// @param username Account name.
        void setSelf(const std::string &username) { _self = username; }
        /// Width of a text drawn with the font of the chat at a size, measured by the renderer.
        using Measure = std::function<float(const std::string &font, const std::string &text, int size)>;
        /// @brief Sets how texts are measured: places the caret and the text after a name.
        /// Without it, an estimate of an average glyph.
        /// @param measure The measure function.
        void setMeasure(Measure measure) { _measure = std::move(measure); }
        /// @brief Sets the layout of the box ("chat" of visuals.json) and its font.
        /// @param visuals The visuals of the game.
        void setVisuals(const rtype::client::Visuals &visuals)
        {
            _look = visuals.chat;
            _font = visuals.font;
        }
        /// @brief Shows the new lines of the log, fades them out, blinks the caret.
        /// @param registry ECS world of the client.
        /// @param log Lines received.
        /// @param dt Seconds since the last update.
        void update(Registry &registry, const rtype::client::ChatLog &log, float dt);
        /// @brief Out of the game: nothing shown, nothing typed.
        /// @param registry ECS world of the client.
        void clear(Registry &registry);

    private:
        float textWidth(const std::string &text) const;

        rtype::client::ChatVisual _look;
        std::string _font = "Audiowide-Regular";

        class Row {
        public:
            std::string name;   // empty on the next rows of a long line
            std::string text;
            bool server = false;
            bool self = false;
            bool console = false;
        };

        void render(Registry &registry);
        std::size_t maxScroll() const;
        void applyAlpha(Registry &registry);
        EntityHandle addText(Registry &registry, const std::string &content, float x, float y, int size);
        void addRect(Registry &registry, float x, float y, float w, float h, uint8_t a);

        std::vector<Row> _rows;
        std::vector<EntityHandle> _entities;
        std::vector<EntityHandle> _fading;   // the rows of the log, faded out when the chat is closed
        std::optional<EntityHandle> _caret;
        std::string _draft;
        std::string _self;
        std::size_t _seen = 0;     // ChatLog::received() at the last render
        std::size_t _scroll = 0;   // rows hidden under the box, 0: the last ones shown
        bool _typing = false;
        float _shown = 0.f;        // seconds left before the rows are hidden
        float _time = 0.f;
        Measure _measure;
};

#endif /* !CHAT_HPP_ */
