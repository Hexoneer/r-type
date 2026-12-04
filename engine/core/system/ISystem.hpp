/*
** R-Type
** File description:
** ISystem
*/

#pragma once

// ECS system interface: update(dt) called once per tick by the Scheduler.
// Systems (collision, rendering, network...) implement this interface.
#include "ecs/Registry.hpp"
#include "../time/Clock.hpp"

/**
 * @brief Interface of an ECS system, executed by the Scheduler.
 *
 * A system processes the entities of the Registry that match the
 * component types it works on, using the Registry query API
 * (getEntitiesWith(), getComponent()).
 */
class ISystem {
public:
    virtual ~ISystem() = default;

    /**
     * @brief Executes one tick of the system.
     *
     * @param registry The ECS world to read from and write to.
     * @param dt Duration of the current tick.
     */
    virtual void update(Registry& registry, Clock::Duration dt) = 0;
};
