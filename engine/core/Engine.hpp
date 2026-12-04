/*
** R-Type
** File description:
** Engine
*/

#pragma once
#include "events/EventBus.hpp"
#include "ressource/RessourceManager.hpp"
#include "time/Clock.hpp"
#include "system/Scheduler.hpp"
#include "time/FixedTimestep.hpp"

/**
 * @brief Facade of the engine: owns the Registry, the Scheduler, the EventBus, the
 * RessourceManager and the FixedTimestep.
 *
 * The game configures the Scheduler with its systems, then calls step() in its main loop.
 * Each step dispatches the events posted on the bus, runs one simulation tick of 60 Hz per
 * accumulated tick (from NetReceive to NetSend), then one rendering pass.
 */
class Engine {
public:
    /// @brief Builds an engine with no system, no entity and no asset.
    Engine();
    /// @brief Destroys the systems, the entities and the assets.
    ~Engine();

    /**
     * @brief Runs one turn of the main loop, timed with the real clock.
     *
     * Calling it in a loop is the same as run().
     */
    void step();

    /**
     * @brief Runs one turn of the main loop with an imposed frame duration
     * (tests and replays).
     *
     * @param frame Duration of the frame to simulate.
     */
    void step(Clock::Duration frame);

    /// @brief Asks the main loop to stop after the current turn.
    void stop() { _running = false; }

    /// @brief Tells whether the main loop is still running.
    /// @return false once stop() was called.
    bool running() const { return _running; }

    /// @brief ECS world of the engine.
    /// @return The Registry holding every entity and component.
    Registry&  registry()  { return _registry; }

    /// @brief Ordered list of the systems run each tick.
    /// @return The Scheduler of the engine.
    Scheduler& scheduler() { return _scheduler; }

    /// @brief Cache of the textures, sounds and fonts.
    /// @return The RessourceManager of the engine.
    RessourceManager& assets() { return _assets; }

    /// @brief Bus of the events between the systems; its posted events are dispatched at each step.
    /// @return The EventBus of the engine.
    EventBus& events() { return _events; }

private:
    // Rejoue les ticks de simulation dus, puis dessine une fois.
    void frame();

    Registry      _registry;
    Scheduler     _scheduler;
    RessourceManager _assets;
    EventBus      _events;
    FixedTimestep _timestep{Clock::Duration{1.0f / 60.0f}};   // simulation step: 60 Hz
    Clock::Duration _fixedDt{1.0f / 60.0f};
    bool          _running = true;
};
