/*
** R-Type
** File description:
** InterpolationClock
*/

#include "InterpolationClock.hpp"
#include <cmath>

namespace rtype::client {

    void InterpolationClock::onServerTick(uint32_t tick)
    {
        _started = true;
        if (tick > _latestTick)
            _latestTick = tick;
    }

    void InterpolationClock::advance(float dtSeconds)
    {
        if (!_started)
            return;
        _renderTick += static_cast<double>(dtSeconds) * TICKS_PER_SECOND;
        const double target = static_cast<double>(_latestTick) - DELAY_TICKS;
        const double gap = target - _renderTick;

        if (std::abs(gap) > SNAP_TICKS)
            _renderTick = target;
        else
            _renderTick += gap * CORRECTION;
    }

    void InterpolationClock::reset()
    {
        _started = false;
        _latestTick = 0;
        _renderTick = 0.0;
    }
}
