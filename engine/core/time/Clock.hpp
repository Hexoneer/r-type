/*
** R-Type
** File description:
** Clock
*/

#pragma once

#include <chrono>

/**
 * @brief Engine clock built on std::chrono::steady_clock.
 *
 * Measures the delta time between two calls to tick() and the total time
 * since the clock started (or was reset). Base of the server's fixed
 * timestep.
 */
class Clock {
public:
    using ClockType = std::chrono::steady_clock;      ///< Monotonic clock type.
    using TimePoint = ClockType::time_point;          ///< Time point type.
    using Duration = std::chrono::duration<float>;   ///< Duration type, in seconds as float.

    Clock();
    ~Clock() = default;

    /**
     * @brief Advances the clock and measures the elapsed time.
     *
     * Updates the delta time (time since the previous tick() call) and
     * the total time (time since construction or the last reset()).
     *
     * @return The delta time of this tick, in seconds.
     */
    float tick();

    /**
     * @brief Restarts the clock as if it had just been constructed.
     */
    void reset();

    /**
     * @brief Returns the delta time measured by the last tick().
     *
     * @return Delta time in seconds.
     */
    float getDeltaTime() const;

    /**
     * @brief Returns the total elapsed time since construction or the
     * last reset().
     *
     * @return Total time in seconds.
     */
    float getTotalTime() const;

private:
    TimePoint _start;
    TimePoint _last;
    float _deltaTime;
    float _totalTime;
};
