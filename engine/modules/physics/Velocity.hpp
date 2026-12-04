/*
** R-Type
** File description:
** Velocity
*/

#pragma once

#include "ecs/IComponents.hpp"

/**
 * @brief ECS component describing how fast an entity moves.
 *
 * All values are in units/second (accelerations in units/second²). The
 * direction is not stored: the system moving the entity decides it (e.g. a
 * missile goes right) and uses advance() for the distance along it, and
 * fall() for the vertical drop caused by gravity.
 */
class Velocity : public IComponents {
public:
    ~Velocity() = default;


    /**
     * @brief Updates the speed for one tick.
     *
     * Adds the acceleration, then removes the slow down; the speed never
     * goes below zero.
     *
     * @param dt Duration of the tick, in seconds.
     */
    void step(float dt) {
        speed += acceleration * dt;
        speed -= slow * dt;
        if (speed < 0.f)
            speed = 0.f;
    }

    /**
     * @brief Distance travelled during one tick along the entity direction.
     *
     * @param dt Duration of the tick, in seconds.
     * @return speed * dt.
     */
    float advance(float dt) const { return speed * dt; }

    /**
     * @brief Distance the entity falls during one tick because of gravity.
     *
     * @param dt Duration of the tick, in seconds.
     * @return gravity * dt (downward).
     */
    float fall(float dt) const { return gravity * dt; }

    float speed = 0.f;          ///< Speed, in units/second.
    float gravity = 0.f;        ///< Vertical drop speed caused by gravity, in units/second (see fall()).
    float acceleration = 0.f;   ///< Speed gained per second, in units/second² (see step()).
    float slow = 0.f;           ///< Speed lost per second, in units/second² (see step()).
};
