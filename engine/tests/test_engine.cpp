/*
** R-Type
** File description:
** test_engine
*/

#include "Engine.hpp"
#include "TestUtils.hpp"

class Counter : public ISystem {
public:
    void update(Registry&, Clock::Duration) override { ++count; }
    int count = 0;
};

class Stopper : public ISystem {
public:
    Stopper(Engine& e, int after) : engine(e), after(after) {}
    void update(Registry&, Clock::Duration) override {
        if (++count >= after) engine.stop();
    }
    Engine& engine;
    int after;
    int count = 0;
};

static const float kStep = 1.0f / 60.0f;

static void testStepRunsTicksAndOneRender()
{
    Engine e;
    auto& logic = e.scheduler().add<Counter>(Phase::Logic);
    auto& render = e.scheduler().add<Counter>(Phase::Render);

    e.step(Clock::Duration{kStep * 3.5f});
    CHECK(logic.count == 3);    // 3 ticks de simulation
    CHECK(render.count == 1);   // un seul rendu par frame

    e.step(Clock::Duration{kStep * 0.2f});   // pas assez pour un tick, mais on dessine quand même
    CHECK(logic.count == 3);
    CHECK(render.count == 2);
}

static void testFrameCap()
{
    Engine e;
    auto& logic = e.scheduler().add<Counter>(Phase::Logic);

    e.step(Clock::Duration{30.0f});   // gel : le rattrapage est borné
    CHECK(logic.count <= 15);
}

static void testStop()
{
    Engine e;

    CHECK(e.running());
    e.stop();
    CHECK(!e.running());
}

static void testStopFromSystem()
{
    Engine e;
    auto& stopper = e.scheduler().add<Stopper>(Phase::Render, e, 3);

    for (int i = 0; i < 10 && e.running(); ++i)
        e.step(Clock::Duration{kStep});   // la boucle appelante s'arrête quand un système appelle stop()
    CHECK(!e.running());
    CHECK(stopper.count == 3);
}

int main()
{
    testStepRunsTicksAndOneRender();
    testFrameCap();
    testStop();
    testStopFromSystem();
    return TEST_MAIN_END();
}
