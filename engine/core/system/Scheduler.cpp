/*
** R-Type
** File description:
** Scheduler
*/

#include "Scheduler.hpp"
#include <algorithm>
#include <typeinfo>
#ifdef __GNUC__
#include <cxxabi.h>
#include <cstdlib>
#include <memory>
#elif defined(_MSC_VER)
#include <string_view>
#endif

namespace {
    // Readable type name of a system (the profiler section name).
    std::string systemName(const ISystem& system)
    {
#ifdef __GNUC__
        int status = 0;
        std::unique_ptr<char, void (*)(void*)> name(abi::__cxa_demangle(typeid(system).name(), nullptr, nullptr, &status), std::free);

        if (status == 0 && name)
            return name.get();
#elif defined(_MSC_VER)
        // typeid(...).name() is decorated on MSVC ("class SlowSystem"):
        // strip the leading "class "/"struct " so profiler sections keep
        // the same names as on GCC/Clang.
        std::string decorated = typeid(system).name();
        for (std::string_view prefix : {"class ", "struct "})
            if (decorated.starts_with(prefix))
                return decorated.substr(prefix.size());
        return decorated;
#endif
        return typeid(system).name();
    }
}

Scheduler::Scheduler()
{
    
}

Scheduler::~Scheduler()
{
}

void Scheduler::tick(Registry& registry, Clock::Duration dt, Phase first, Phase last)
{
    const size_t end = std::min(index(last), _phases.size() - 1);

    for (size_t p = index(first); p <= end; ++p)
        for (auto& entry : _phases[p]) {
            if (!entry.enabled || (!entry.name.empty() && _activeSceneSystems.count(entry.name) == 0))
                continue;
            if (!_profiler.enabled()) {
                entry.system->update(registry, dt);
                continue;
            }
            const auto start = Profiler::Clock::now();

            entry.system->update(registry, dt);
            _profiler.record(systemName(*entry.system), Profiler::Clock::now() - start);
        }
}

void Scheduler::setEnabled(const ISystem& system, bool enabled)
{
    for (auto& phase : _phases)
        for (auto& entry : phase)
            if (entry.system.get() == &system)
                entry.enabled = enabled;
}
