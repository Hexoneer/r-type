/*
** R-Type
** File description:
** FixedTimestep
*/

#pragma once

#include "Clock.hpp"

/**
 * @brief Fixed-timestep accumulator: converts a variable frame rate into
 * a fixed simulation rate.
 *
 * Each call to advance() accumulates the real time elapsed since the
 * previous call (clamped to maxFrame to avoid the "death spiral" after a
 * long stall). The simulation loop then calls shouldTick() as long as it
 * returns true, running one fixed step per iteration. Rendering can use
 * alpha() to interpolate between the last two simulation states.
 */
class FixedTimestep {
public:
    /**
     * @brief Constructs the timestep.
     *
     * @param step Duration of one simulation step.
     * @param maxFrame Upper bound on the time accumulated by a single
     * advance() call (0.25 s by default).
     */
    explicit FixedTimestep(Clock::Duration step, Clock::Duration maxFrame = Clock::Duration{0.25f});

    /**
     * @brief Measures the real time elapsed since the previous call and
     * adds it to the accumulator.
     *
     * Must be called once per loop turn.
     */
    void advance();
    /**
     * @brief Same as advance() with an imposed frame duration (tests, replays):
     * the clock is not read.
     *
     * @param frame Duration added to the accumulator.
     */
    void advance(Clock::Duration frame);

    /**
     * @brief Checks whether a simulation step is due.
     *
     * Consumes one step from the accumulator each time it returns true.
     * Call repeatedly until it returns false.
     *
     * @return true while the accumulator covers at least one step.
     */
    bool shouldTick();

    /**
     * @brief Returns the fixed simulation step.
     *
     * @return The duration of one simulation step.
     */
    Clock::Duration step() const;

    /**
     * @brief Returns the real duration of the last frame, as measured by
     * advance() (after clamping).
     *
     * @return The duration of the last frame.
     */
    Clock::Duration frameDt() const;

    /**
     * @brief Returns the simulation progress inside the current step.
     *
     * @return Accumulated time as a fraction of one step, in [0, 1[;
     * usable to interpolate rendering between two simulation states.
     */
    float alpha() const;

private:
    Clock::Duration  _step;
    Clock::Duration  _maxFrame;
    Clock::Duration  _accumulator{0.0f};
    Clock::Duration  _frameDt{0.0f};
    Clock::TimePoint _last;
};
