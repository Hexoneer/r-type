/*
** ShipTiltSystem
** File description:
** ShipTiltSystem
*/

#ifndef SHIPTILTSYSTEM_HPP_
#define SHIPTILTSYSTEM_HPP_

#include "../Visuals/Visuals.hpp"
#include "system/ISystem.hpp"

/**
 * @brief Tilts the ships when they go up or down, like the original game: picks the column of
 * the player sheet (5 tilts).
 */
class ShipTiltSystem : public ISystem {
    public:
        /// @brief Builds the system.
        /// @param tilt How the ships tilt (visuals.json "ship_tilt").
        explicit ShipTiltSystem(const rtype::client::ShipTiltVisual &tilt = {}) : _tilt(tilt) {}
        ~ShipTiltSystem() override = default;

        /// @brief Runs the system for one tick.
        /// @param registry ECS world of the client.
        /// @param dt Duration of the tick.
        void update(Registry &registry, Clock::Duration dt) override;

    private:
        rtype::client::ShipTiltVisual _tilt;
};

#endif /* !SHIPTILTSYSTEM_HPP_ */
