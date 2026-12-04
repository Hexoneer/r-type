/*
** ShipTilt
** File description:
** ShipTilt
*/

#ifndef SHIPTILT_HPP_
#define SHIPTILT_HPP_

#include "ecs/IComponents.hpp"

/**
 * @brief Tilt of a player ship, deduced from its vertical moves.
 *
 * The sheet has 5 columns of the same width: the level ship in the middle, the 2 tilted up on its
 * right and the 2 tilted down on its left.
 */
class ShipTilt : public IComponents {
    public:
        /// @brief Builds a level ship.
        /// @param y Vertical position of the ship.
        /// @param levelX Left edge of the level column in the sheet.
        /// @param columnWidth Distance between two columns.
        ShipTilt(float y, float levelX, float columnWidth) : lastY(y), levelX(levelX), columnWidth(columnWidth) {}
        ~ShipTilt() override = default;

        float lastY;              ///< Vertical position at the previous tick.
        float levelX;             ///< Left edge of the level column in the sheet.
        float columnWidth;        ///< Distance between two columns.
        float amount = 0.f;       ///< -1: fully tilted down, 1: fully up.
        int direction = 0;        ///< Direction of the last move: 1 up, -1 down, 0 still.
        float stillTime = 0.f;    ///< Seconds since the last move.
};

#endif /* !SHIPTILT_HPP_ */
