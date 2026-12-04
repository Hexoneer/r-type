/*
** R-Type
** File description:
** Gun
*/

#pragma once
#include "ecs/IComponents.hpp"

/**
 * @brief Lets a monster fire enemy missiles: it shoots when `cooldown` (seconds)
 * reaches zero.
 *
 * The script scripts/enemy_shoot_system.py counts it down and sets the next delay,
 * picked between `min` and `max` seconds.
 */
class Gun : public IComponents {
public:
    /// @brief Builds a gun.
    /// @param cooldown Seconds before the first shot.
    /// @param min Shortest delay between two shots (seconds).
    /// @param max Longest delay between two shots (seconds).
    explicit Gun(float cooldown, float min = 1.5f, float max = 3.f) : cooldown(cooldown), min(min), max(max) {}
    ~Gun() override = default;

    float cooldown; ///< Seconds before the next shot.
    float min;   ///< Shortest delay between two shots (seconds).
    float max;   ///< Longest delay between two shots (seconds).
};
