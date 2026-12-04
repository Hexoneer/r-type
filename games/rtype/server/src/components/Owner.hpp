/*
** R-Type
** File description:
** Owner
*/

#pragma once
#include "ecs/IComponents.hpp"
#include <cstdint>

/// @brief Player who fired a missile (gets the points of what it destroys).
class Owner : public IComponents {
public:
    /// @brief Builds the owner.
    /// @param playerId Seat of the shooter.
    explicit Owner(uint8_t playerId) : playerId(playerId) {}
    ~Owner() override = default;

    uint8_t playerId;   ///< Seat of the shooter.
};
