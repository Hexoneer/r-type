/*
** R-Type
** File description:
** Profiler
*/

#pragma once

#include <chrono>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

/**
 * @brief Measures how long named sections take (systems, or any code wrapped in a Scope).
 *
 * Disabled by default: record() then costs one branch. One Profiler is not
 * thread-safe: each Scheduler (so each server room) owns its own.
 *
 * @code
 * profiler.setEnabled(true);
 * { Profiler::Scope s(profiler, "load"); loadStuff(); }
 * std::cout << profiler.report();
 * @endcode
 */
class Profiler {
public:
    using Clock = std::chrono::steady_clock; ///< Clock used for the measures.

    /// Statistics of one section since the last reset().
    class Stat {
    public:
        std::string name;     ///< Name of the section.
        uint64_t calls = 0;   ///< Number of measures.
        double totalMs = 0.0; ///< Sum of the measures, in milliseconds.
        double maxMs = 0.0;   ///< Longest measure, in milliseconds.
        double lastMs = 0.0;  ///< Last measure, in milliseconds.

        /// @brief Mean duration of the section.
        /// @return totalMs / calls, or 0 if never called.
        double averageMs() const { return calls ? totalMs / double(calls) : 0.0; }
    };

    /// Times its own lifetime and records it under @p name.
    class Scope {
    public:
        /// @brief Starts timing.
        /// @param profiler Profiler that receives the measure.
        /// @param name Name of the section.
        Scope(Profiler& profiler, const std::string& name)
            : _profiler(profiler), _name(name), _start(Clock::now()) {}
        /// @brief Stops timing and records the measure.
        ~Scope() { _profiler.record(_name, Clock::now() - _start); }
        Scope(const Scope&) = delete;
        Scope& operator=(const Scope&) = delete;

    private:
        Profiler& _profiler;
        const std::string _name;   // a copy: the caller may pass a temporary ("load")
        Clock::time_point _start;
    };

    /// @brief Turns the measures on or off.
    /// @param enabled true to measure.
    void setEnabled(bool enabled) { _enabled = enabled; }

    /// @brief Tells whether measures are taken.
    /// @return true if enabled.
    bool enabled() const { return _enabled; }

    /// @brief Adds one measure to the section @p name (ignored while disabled).
    /// @param name Name of the section.
    /// @param elapsed Duration measured.
    void record(const std::string& name, Clock::duration elapsed);

    /// @brief Forgets every measure.
    void reset();

    /// @brief Statistics of every section, the slowest (total time) first.
    /// @return One Stat per section.
    std::vector<Stat> stats() const;

    /// @brief Statistics of one section.
    /// @param name Name of the section.
    /// @return Its Stat; calls == 0 if it was never recorded.
    Stat stat(const std::string& name) const;

    /// @brief Text table of stats(): calls, average, max and total time of each section.
    /// @return The table, one line per section.
    std::string report() const;

private:
    bool _enabled = false;
    std::unordered_map<std::string, Stat> _stats;
};
