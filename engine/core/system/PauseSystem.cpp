/*
** R-Type
** File description:
** PauseSystem
*/

#include "PauseSystem.hpp"
#include <utility>

PauseSystem::PauseSystem(Scheduler& scheduler, std::function<bool()> paused, std::vector<const ISystem*> systems)
    : _scheduler(scheduler), _paused(std::move(paused)), _systems(std::move(systems))
{
}

void PauseSystem::update(Registry&, Clock::Duration)
{
    const bool paused = _paused();

    for (const ISystem* system : _systems)
        _scheduler.setEnabled(*system, !paused);
}
