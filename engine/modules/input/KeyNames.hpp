/*
** R-Type
** File description:
** KeyNames
*/

#pragma once

#include "Keyboard.hpp"
#include <optional>
#include <string>

/**
 * @brief Name of a key, to show it (controls screen) and to store it (settings file).
 *
 * @param key The key.
 * @return Its name in capitals ("A", "SPACE", "NUMPAD 1"...); "?" for Unknown and Count.
 */
std::string keyName(Keyboard key);

/**
 * @brief The key of a name given by keyName().
 *
 * @param name The name, in any case.
 * @return The key, or nothing for an unknown name.
 */
std::optional<Keyboard> keyFromName(const std::string& name);
