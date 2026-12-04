/*
** R-Type
** File description:
** Scheduler
*/

#pragma once

#include <array>
#include <functional>
#include <memory>
#include <string>
#include <unordered_set>
#include <vector>
#include <iostream>
#include "ISystem.hpp"
#include "Profiler.hpp"

/**
 * @brief Groups of systems; the order of this enum is the order of execution.
 *
 * A simulation tick covers NetReceive..NetSend, rendering is the Render phase alone.
 */
enum class Phase {
    NetReceive, ///< Reads the packets received from the network.
    Input,      ///< Reads the keyboard and the gamepads.
    Logic,      ///< Game rules.
    Physics,    ///< Moves and collisions.
    Net,        ///< Prepares what is sent on the network.
    NetSend,    ///< Sends the packets.
    Render,     ///< Draws the frame (once per frame, not per tick).
    Count       ///< Number of phases; must stay last (size of the phase table).
};

/**
 * @brief Owns the systems and executes them grouped by Phase.
 *
 * Systems are registered with add() and executed in phase declaration
 * order. Systems can be disabled at runtime through their Entry.
 *
 * A system added with addSceneSystem() has a name and only runs while the
 * current scene lists it (setSceneSystems(), called by the SceneManager).
 * The others run in every scene.
 */
class Scheduler {
public:
    /// @brief Builds a scheduler with no system.
    Scheduler();
    /// @brief Destroys the scheduler and its systems.
    ~Scheduler();

    /**
     * @brief Registers a system built in place for the given phase.
     *
     * @tparam S System type to instantiate.
     * @tparam Args Types of the constructor arguments.
     * @param phase Phase the system is executed in.
     * @param args Constructor arguments forwarded to the system.
     * @return Reference to the registered system.
     */
    template<class S, class... Args>
    S& add(Phase phase, Args&&... args) {
        auto sys = std::make_unique<S>(std::forward<Args>(args)...);
        S& ref = *sys;
        _phases[index(phase)].push_back({std::move(sys), true, {}});   // no name: runs in every scene
        return ref;
    }

    /**
     * @brief Registers a system that only runs in the scenes listing @p name in their "systems".
     *
     * Same as add() otherwise: it runs at this place of its phase, so the order between the
     * systems stays the one of the registration.
     *
     * @tparam S System type to instantiate.
     * @param name Name listed in the "systems" of the scene files.
     * @param phase Phase the system is executed in.
     * @param args Constructor arguments forwarded to the system.
     * @return Reference to the registered system.
     */
    template<class S, class... Args>
    S& addSceneSystem(const std::string& name, Phase phase, Args&&... args) {
        S& ref = add<S>(phase, std::forward<Args>(args)...);
        _phases[index(phase)].back().name = name;
        _sceneSystemNames.insert(name);
        return ref;
    }

    /// @brief Tells whether a system was registered under @p name with addSceneSystem().
    /// @param name Name of the scene system.
    /// @return true if it is registered.
    bool hasSceneSystem(const std::string& name) const { return _sceneSystemNames.count(name) != 0; }

    /**
     * @brief Names of the scene systems to run from now on: the other ones stop.
     *
     * None at the start: only the systems added with add() run.
     *
     * @param names Names given to addSceneSystem().
     */
    void setSceneSystems(std::unordered_set<std::string> names) { _activeSceneSystems = std::move(names); }

    /**
     * @brief Turns a registered system on or off: an off one is skipped by tick() until turned on again.
     *
     * Does nothing if @p system was not registered here.
     *
     * @param system The system.
     * @param enabled false to skip it.
     */
    void setEnabled(const ISystem& system, bool enabled);

    /**
     * @brief Runs every enabled system of the phases between @p first
     * and @p last, in phase declaration order.
     *
     * @param registry The ECS world passed to each system.
     * @param dt Duration passed to each system update.
     * @param first First phase to execute.
     * @param last Last phase to execute (inclusive).
     */
    void tick(Registry& registry, Clock::Duration dt, Phase first, Phase last);

    /**
     * @brief Per-system timings of tick(); call profiler().setEnabled(true) to measure.
     *
     * @return The Profiler of this scheduler.
     */
    Profiler& profiler() { return _profiler; }

    /**
     * @brief A registered system and its execution state.
     */
    class Entry {
    public:
        std::unique_ptr<ISystem> system;  ///< The registered system.
        bool enabled;                    ///< false to skip the system during tick().
        std::string name;                ///< Scene system name (addSceneSystem()); empty = every scene.
    };

private:
    std::unordered_set<std::string> _sceneSystemNames;
    std::unordered_set<std::string> _activeSceneSystems;
    Profiler _profiler;
    size_t index(Phase p) { return static_cast<size_t>(p); }
    std::array<std::vector<Entry>, static_cast<size_t>(Phase::Count)> _phases;
};
