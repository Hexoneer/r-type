/*
** R-Type
** File description:
** ChatLog
*/

#include "ChatLog.hpp"
#include <utility>

namespace rtype::client {

    void ChatLog::push(std::string username, std::string text)
    {
        _lines.push_back(Line{std::move(username), std::move(text)});
        _received++;
        if (_lines.size() > MAX)
            _lines.pop_front();
    }

    void ChatLog::pushConsole(std::string text)
    {
        push("", std::move(text));
        _lines.back().console = true;
    }

    void ChatLog::clear()
    {
        _lines.clear();
    }
}
