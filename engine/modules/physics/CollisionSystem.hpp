/*
** R-Type
** File description:
** CollisionSystem
*/

#pragma once

#include <set>
#include <utility>
#include <vector>
#include "system/ISystem.hpp"
#include "CollisionEvents.hpp"
#include "events/EventBus.hpp"
#include "Rigidbody2D.hpp"

/**
 * @brief ECS system detecting overlaps between Rigidbody2D components.
 *
 * Every tick, each pair of alive entities owning a Rigidbody2D whose filters
 * have layers allowed to collide (see allow()) and whose boxes overlap produces one CollisionEvent,
 * readable with collisions() until the next update(), and also published on an EventBus if given
 * one (publishTo()). Run it on the server
 * (authoritative), in Phase::Physics; the game logic reads the result in a
 * later phase.
 */
class CollisionSystem : public ISystem {
public:
    CollisionSystem() = default;
    ~CollisionSystem() override = default;

    /**
     * @brief Declares that two layers collide together.
     *
     * Symmetric, and a layer may be allowed with itself. Layers never
     * allowed are ignored: by default nothing collides.
     *
     * @param layerA First layer number.
     * @param layerB Second layer number.
     */
    void allow(int layerA, int layerB);

    /**
     * @brief Tells whether two layers were declared as colliding.
     *
     * @param layerA First layer number.
     * @param layerB Second layer number.
     * @return true if allow() was called for this pair.
     */
    bool isAllowed(int layerA, int layerB) const;

    /**
     * @brief Detects the collisions of the current world state.
     *
     * Clears the previous results, then tests every pair of bodies.
     *
     * @param registry The ECS world.
     * @param dt Unused.
     */
    void update(Registry& registry, Clock::Duration dt) override;

    /**
     * @brief Returns the collisions found by the last update().
     *
     * @return The collisions, ordered by entity slot.
     */
    const std::vector<CollisionEvent>& collisions() const { return _events; }

    /**
     * @brief Also publishes each collision on a bus, as it is found (EventBus::publish()).
     *
     * @param bus The bus (the one of the Engine), nullptr to stop; must outlive the system.
     */
    void publishTo(EventBus* bus) { _bus = bus; }

private:
    std::set<std::pair<int, int>> _rules;   // pairs stored as (min, max)
    std::vector<CollisionEvent> _events;
    EventBus* _bus = nullptr;
};
