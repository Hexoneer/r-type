/*
** R-Type
** File description:
** ChatLog
*/

#pragma once

#include <cstddef>
#include <deque>
#include <string>

namespace rtype::client {

    /**
     * @brief Last chat lines received from the server, oldest first.
     *
     * Filled by the ClientNetSystem, read by the chat display.
     */
    class ChatLog {
        public:
            /// @brief One chat line.
            class Line {
                public:
                    std::string username;   ///< Author; empty for an announcement of the server.
                    std::string text;       ///< The line.
                    bool console = false;   ///< Answer of a command typed in the chat, never sent.

                    /// @brief Tells whether the line is an announcement of the server.
                    /// @return true without author and not from the console.
                    bool fromServer() const { return username.empty() && !console; }
            };

            static constexpr std::size_t MAX = 100;   ///< Lines kept: what the chat box can scroll back to.

            /**
             * @brief Adds a line, dropping the oldest one above MAX.
             *
             * @param username Author; empty for the server.
             * @param text The line.
             */
            void push(std::string username, std::string text);
            /// @brief Adds an answer of the console, shown only on this client.
            /// @param text The line.
            void pushConsole(std::string text);
            /// @brief Forgets every line.
            void clear();

            /// @brief Lines kept, oldest first.
            /// @return The lines.
            const std::deque<Line> &lines() const { return _lines; }
            /// @brief Lines pushed since the start, also counting the dropped ones: changes on every new line.
            /// @return The count.
            std::size_t received() const { return _received; }

        private:
            std::deque<Line> _lines;
            std::size_t _received = 0;
    };
}
