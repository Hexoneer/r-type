/*
** R-Type
** File description:
** KeyNames
*/

#include "KeyNames.hpp"
#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>

namespace {
    constexpr std::size_t KeyCount = static_cast<std::size_t>(Keyboard::Count);

    // Names in the order of the Keyboard enum.
    std::array<std::string, KeyCount> buildNames()
    {
        std::array<std::string, KeyCount> names;
        std::size_t i = 0;

        names[i++] = "?";
        for (char c = 'A'; c <= 'Z'; ++c)
            names[i++] = std::string(1, c);
        for (char c = '0'; c <= '9'; ++c)
            names[i++] = std::string(1, c);
        for (int f = 1; f <= 24; ++f)
            names[i++] = "F" + std::to_string(f);
        for (int n = 0; n <= 9; ++n)
            names[i++] = "NUMPAD " + std::to_string(n);
        for (const char* name : {"NUMPAD +", "NUMPAD -", "NUMPAD *", "NUMPAD /", "NUMPAD .", "NUMPAD ENTER", "NUMPAD =",
                                 "NUM LOCK", "UP", "DOWN", "LEFT", "RIGHT", "INSERT", "DELETE", "HOME", "END", "PAGE UP",
                                 "PAGE DOWN", "BACKSPACE", "ENTER", "TAB", "SPACE", "ESCAPE", "LEFT SHIFT", "RIGHT SHIFT",
                                 "LEFT CTRL", "RIGHT CTRL", "LEFT ALT", "RIGHT ALT", "LEFT SUPER", "RIGHT SUPER", "MENU",
                                 "CAPS LOCK", "SCROLL LOCK", "PRINT SCREEN", "PAUSE", "`", "-", "=", "[", "]", "\\", ";", "'",
                                 ",", ".", "/", "< >", "PLAY", "STOP", "NEXT", "PREVIOUS", "VOLUME UP", "VOLUME DOWN", "MUTE",
                                 "BROWSER BACK", "BROWSER FORWARD", "BROWSER REFRESH", "BROWSER STOP", "BROWSER SEARCH",
                                 "BROWSER FAVORITES", "BROWSER HOME"}) {
            if (i < KeyCount)
                names[i++] = name;
        }
        return names;
    }

    const std::array<std::string, KeyCount>& names()
    {
        static const std::array<std::string, KeyCount> table = buildNames();

        return table;
    }
}

std::string keyName(Keyboard key)
{
    const std::size_t index = static_cast<std::size_t>(key);

    return index < KeyCount ? names()[index] : "?";
}

std::optional<Keyboard> keyFromName(const std::string& name)
{
    std::string wanted = name;

    std::transform(wanted.begin(), wanted.end(), wanted.begin(), [](unsigned char c) { return std::toupper(c); });
    for (std::size_t i = 1; i < KeyCount; ++i) {
        if (names()[i] == wanted)
            return static_cast<Keyboard>(i);
    }
    return std::nullopt;
}
