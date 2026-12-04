/*
** R-Type
** File description:
** test_scheduler
*/

#include "system/PauseSystem.hpp"
#include "system/Scheduler.hpp"
#include "TestUtils.hpp"
#include <vector>

class Recorder : public ISystem {
public:
    Recorder(std::vector<int>& log, int id) : log(log), id(id) {}
    void update(Registry&, Clock::Duration) override { log.push_back(id); }
    std::vector<int>& log;
    int id;
};

static const Clock::Duration kDt{1.0f / 60.0f};

static void testPhaseOrder()
{
    Registry r;
    Scheduler s;
    std::vector<int> log;

    // Ajoutés volontairement dans le désordre : l'ordre d'exécution vient de la phase, pas de l'ajout.
    s.add<Recorder>(Phase::Render, log, 6);
    s.add<Recorder>(Phase::NetSend, log, 5);
    s.add<Recorder>(Phase::Net, log, 4);
    s.add<Recorder>(Phase::Physics, log, 3);
    s.add<Recorder>(Phase::Logic, log, 2);
    s.add<Recorder>(Phase::Input, log, 1);
    s.add<Recorder>(Phase::NetReceive, log, 0);

    s.tick(r, kDt, Phase::NetReceive, Phase::Render);
    CHECK((log == std::vector<int>{0, 1, 2, 3, 4, 5, 6}));
}

static void testSimulationVsRender()
{
    Registry r;
    Scheduler s;
    std::vector<int> log;

    s.add<Recorder>(Phase::Logic, log, 1);
    s.add<Recorder>(Phase::Render, log, 2);

    s.tick(r, kDt, Phase::NetReceive, Phase::NetSend);   // un tick de simulation : pas de rendu
    CHECK((log == std::vector<int>{1}));
    s.tick(r, kDt, Phase::Render, Phase::Render);
    CHECK((log == std::vector<int>{1, 2}));
}

static void testSamePhaseKeepsInsertionOrder()
{
    Registry r;
    Scheduler s;
    std::vector<int> log;

    s.add<Recorder>(Phase::Logic, log, 1);
    s.add<Recorder>(Phase::Logic, log, 2);
    s.add<Recorder>(Phase::Logic, log, 3);
    s.tick(r, kDt, Phase::Logic, Phase::Logic);
    CHECK((log == std::vector<int>{1, 2, 3}));
}

static void testInvalidRangeIsSafe()
{
    Registry r;
    Scheduler s;
    std::vector<int> log;

    s.add<Recorder>(Phase::Render, log, 1);
    s.tick(r, kDt, Phase::Render, Phase::Count);   // `last` hors tableau : borné, pas de lecture hors limites
    CHECK((log == std::vector<int>{1}));
    s.tick(r, kDt, Phase::Render, Phase::Input);   // first > last : rien ne tourne
    CHECK((log == std::vector<int>{1}));
}

static void testPauseSystem()
{
    Registry r;
    Scheduler s;
    std::vector<int> log;
    bool paused = true;
    const Recorder& stopped = s.add<Recorder>(Phase::Logic, log, 1);

    s.add<Recorder>(Phase::Logic, log, 2);
    // In an earlier phase: the systems it stops are skipped from the same tick.
    s.add<PauseSystem>(Phase::Input, s, [&paused]() { return paused; }, std::vector<const ISystem*>{&stopped});
    s.tick(r, kDt, Phase::NetReceive, Phase::NetSend);
    CHECK((log == std::vector<int>{2}));
    paused = false;
    s.tick(r, kDt, Phase::NetReceive, Phase::NetSend);
    CHECK((log == std::vector<int>{2, 1, 2}));
}

int main()
{
    testPhaseOrder();
    testSimulationVsRender();
    testSamePhaseKeepsInsertionOrder();
    testInvalidRangeIsSafe();
    testPauseSystem();
    return TEST_MAIN_END();
}
