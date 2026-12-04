/*
** R-Type
** File description:
** FixedTimestep
*/

#include "FixedTimestep.hpp"

FixedTimestep::FixedTimestep(Clock::Duration step, Clock::Duration maxFrame)
    : _step(step), _maxFrame(maxFrame), _last(Clock::ClockType::now())
{
}

void FixedTimestep::advance()
{
    const Clock::TimePoint now = Clock::ClockType::now();

    advance(now - _last);
    _last = now;
}

void FixedTimestep::advance(Clock::Duration frame)
{
    if (frame > _maxFrame)       // évite la « spirale de la mort »
        frame = _maxFrame;
    _frameDt = frame;
    _accumulator += frame;
}

bool FixedTimestep::shouldTick()
{
    if (_accumulator < _step)
        return false;
    _accumulator -= _step;
    return true;
}

Clock::Duration FixedTimestep::step() const
{
    return _step;
}

Clock::Duration FixedTimestep::frameDt() const
{
    return _frameDt;
}

float FixedTimestep::alpha() const
{
    return _accumulator / _step;
}
