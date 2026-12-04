/*
** R-Type
** File description:
** Reward
*/

#pragma once
#include "ecs/IComponents.hpp"
#include <cstdint>

/// @brief Points given to the player who destroys a monster.
class Reward : public IComponents {
public:
    /// @brief Builds the reward.
    /// @param points Points given.
    explicit Reward(uint32_t points) : points(points) {}
    ~Reward() override = default;

    uint32_t points;   ///< Points given.
};
