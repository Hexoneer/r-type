/*
** Log
** File description:
** Log
*/

#pragma once

#include <sstream>
#include <string>

namespace rtype::server {

    /**
     * @brief One line of the server log, written in one go when it goes out of scope.
     *
     * @code
     * LogLine() << "[room " << id << "] wave " << wave;
     * @endcode
     *
     * The rooms, the network and the admin console each run in their own
     * thread: a lock keeps their lines from mixing. The newline is added here.
     */
    class LogLine {
        public:
            /// @brief Where the line goes.
            enum class Level {
                Info,  ///< Standard output.
                Error  ///< Error output.
            };

            /// @brief Starts a line.
            /// @param level Where the line goes.
            explicit LogLine(Level level = Level::Info) : _level(level) {}
            /// @brief Writes the line and its newline.
            ~LogLine();

            LogLine(const LogLine &) = delete;
            LogLine &operator=(const LogLine &) = delete;

            /// @brief Appends a value to the line.
            /// @param value Anything a std::ostream can write.
            /// @return This line, to chain.
            template <typename T>
            LogLine &operator<<(const T &value)
            {
                _line << value;
                return *this;
            }

        private:
            Level _level;
            std::ostringstream _line;
    };
}
