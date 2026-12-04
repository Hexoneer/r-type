/*
** R-Type
** File description:
** Action
*/

#pragma once

#include <cstdint>
#include <type_traits>

/**
 * @brief Identifier of a logical action of the game (move, shoot...), independent of the
 * physical keys bound to it.
 *
 * The engine knows no action: the game declares its own, usually as an enum whose values are
 * the identifiers, and binds keys to them (InputSystem::bind()).
 */
using ActionId = std::uint16_t;

/**
 * @brief An enum usable as an action: its values convert to an ActionId.
 *
 * @tparam E The enum type.
 */
template <typename E>
concept ActionEnum = std::is_enum_v<E>;

/**
 * @brief Converts an action of the game to its identifier.
 *
 * @param action The action.
 * @return Its identifier.
 */
template <ActionEnum E>
constexpr ActionId actionId(E action)
{
    return static_cast<ActionId>(action);
}
