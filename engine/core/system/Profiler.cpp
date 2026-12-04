/*
** R-Type
** File description:
** Profiler
*/

#include "Profiler.hpp"
#include <algorithm>
#include <cstdio>

void Profiler::record(const std::string& name, Clock::duration elapsed)
{
    if (!_enabled)
        return;
    const double ms = std::chrono::duration<double, std::milli>(elapsed).count();
    Stat& s = _stats[name];

    s.name = name;
    ++s.calls;
    s.totalMs += ms;
    s.lastMs = ms;
    s.maxMs = std::max(s.maxMs, ms);
}

void Profiler::reset()
{
    _stats.clear();
}

std::vector<Profiler::Stat> Profiler::stats() const
{
    std::vector<Stat> result;

    for (const auto& entry : _stats)
        result.push_back(entry.second);
    std::sort(result.begin(), result.end(), [](const Stat& a, const Stat& b) { return a.totalMs > b.totalMs; });
    return result;
}

Profiler::Stat Profiler::stat(const std::string& name) const
{
    const auto it = _stats.find(name);

    return it == _stats.end() ? Stat{name} : it->second;
}

std::string Profiler::report() const
{
    std::string out;
    char line[256];

    std::snprintf(line, sizeof(line), "%-40s %9s %10s %10s %11s\n", "section", "calls", "avg (ms)", "max (ms)", "total (ms)");
    out += line;
    for (const Stat& s : stats()) {
        std::snprintf(line, sizeof(line), "%-40.40s %9llu %10.4f %10.4f %11.3f\n", s.name.c_str(),
                      static_cast<unsigned long long>(s.calls), s.averageMs(), s.maxMs, s.totalMs);
        out += line;
    }
    return out;
}
