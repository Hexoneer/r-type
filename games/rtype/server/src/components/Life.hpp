/*
** R-Type
** File description:
** Life
*/

#pragma once
#include "ecs/IComponents.hpp"

/**
 * @brief Hit points of an entity (player ship, monster).
 *
 * While `invincible` is above zero the entity ignores damage; scripts/life_system.py
 * counts it down. Damage is applied by HitSystem.
 */
class Life : public IComponents {
public:
    /// @brief Builds the life of an entity.
    /// @param hp Hit points.
    explicit Life(int hp) : hp(hp) {}
    ~Life() override = default;

    int hp;                   ///< Hit points left.
    float invincible = 0.f;   ///< Seconds of invincibility left.
};
