/*
** R-Type
** File description:
** test_profiler
*/

#include "system/Scheduler.hpp"
#include "TestUtils.hpp"
#include <thread>

class SlowSystem : public ISystem {
public:
    void update(Registry&, Clock::Duration) override { std::this_thread::sleep_for(std::chrono::milliseconds(5)); }
};

class FastSystem : public ISystem {
public:
    void update(Registry&, Clock::Duration) override {}
};

int main()
{
    Registry registry;
    Scheduler scheduler;
    const Clock::Duration dt{1.0f / 60.0f};

    scheduler.add<SlowSystem>(Phase::Logic);
    scheduler.add<FastSystem>(Phase::Logic);

    // disabled by default: nothing recorded
    scheduler.tick(registry, dt, Phase::NetReceive, Phase::Render);
    CHECK(scheduler.profiler().stats().empty());

    scheduler.profiler().setEnabled(true);
    for (int i = 0; i < 3; ++i)
        scheduler.tick(registry, dt, Phase::NetReceive, Phase::Render);

    const Profiler::Stat slow = scheduler.profiler().stat("SlowSystem");
    CHECK(slow.calls == 3);
    CHECK(slow.averageMs() >= 4.0);
    CHECK(slow.maxMs >= slow.averageMs());
    CHECK(scheduler.profiler().stat("FastSystem").calls == 3);
    CHECK(scheduler.profiler().stats().front().name == "SlowSystem");  // slowest first
    CHECK(scheduler.profiler().report().find("SlowSystem") != std::string::npos);

    // manual section
    {
        const std::string name = "section";
        Profiler::Scope scope(scheduler.profiler(), name);
    }
    CHECK(scheduler.profiler().stat("section").calls == 1);

    scheduler.profiler().reset();
    CHECK(scheduler.profiler().stats().empty());
    return TEST_MAIN_END();
}
