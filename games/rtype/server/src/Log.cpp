/*
** Log
** File description:
** Log
*/

#include "Log.hpp"

#include <iostream>
#include <mutex>

namespace rtype::server {

    namespace {
        std::mutex logMutex;
    }

    LogLine::~LogLine()
    {
        std::lock_guard<std::mutex> lock(logMutex);
        std::ostream &out = _level == Level::Error ? std::cerr : std::cout;

        out << _line.str() << '\n' << std::flush;
    }
}
