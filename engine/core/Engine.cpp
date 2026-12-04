/*
** R-Type
** File description:
** Engine
*/

#include "Engine.hpp"
#include <chrono>
#include <thread>

Engine::Engine()
{
}

Engine::~Engine()
{
}

void Engine::frame()
{
    _events.dispatch();
    while (_timestep.shouldTick())
        _scheduler.tick(_registry, _timestep.step(), Phase::NetReceive, Phase::NetSend);

    _scheduler.tick(_registry, _timestep.frameDt(), Phase::Render, Phase::Render);
}

void Engine::step()
{
    _timestep.advance();
    frame();
}

void Engine::step(Clock::Duration frameDuration)
{
    _timestep.advance(frameDuration);
    frame();
}
