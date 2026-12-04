/*
** R-Type
** File description:
** Clock
*/

#include "Clock.hpp"

Clock::Clock()
    : _start(ClockType::now()), _last(_start), _deltaTime(0.0f), _totalTime(0.0f)
{
}

float Clock::tick()
{
    const TimePoint now = ClockType::now();

    _deltaTime = Duration(now - _last).count();
    _totalTime = Duration(now - _start).count();
    _last = now;
    return _deltaTime;
}

void Clock::reset()
{
    _start = ClockType::now();
    _last = _start;
    _deltaTime = 0.0f;
    _totalTime = 0.0f;
}

float Clock::getDeltaTime() const
{
    return _deltaTime;
}

float Clock::getTotalTime() const
{
    return _totalTime;
}
