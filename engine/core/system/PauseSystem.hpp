/*
** R-Type
** File description:
** PauseSystem
*/

#pragma once

#include "ISystem.hpp"
#include "Scheduler.hpp"
#include <functional>
#include <vector>

/**
 * @brief Stops a set of systems while a condition holds (a pause).
 *
 * On each update, the systems given to the constructor are turned off in the
 * Scheduler while @p paused returns true, and on again once it returns false.
 * Register it before the systems it stops: they are skipped from the same tick.
 */
class PauseSystem : public ISystem {
public:
    /**
     * @brief Builds the pause system.
     *
     * @param scheduler Scheduler where the systems are turned off and on.
     * @param paused Returns true while the game is paused.
     * @param systems Systems stopped during the pause.
     */
    PauseSystem(Scheduler& scheduler, std::function<bool()> paused, std::vector<const ISystem*> systems);
    ~PauseSystem() override = default;

    void update(Registry& registry, Clock::Duration dt) override;

private:
    Scheduler& _scheduler;
    std::function<bool()> _paused;
    std::vector<const ISystem*> _systems;
};
