/*
** R-Type
** File description:
** test_timestep
*/

#include "time/FixedTimestep.hpp"
#include "TestUtils.hpp"
#include <cmath>

static int drain(FixedTimestep& t)
{
    int n = 0;

    while (t.shouldTick())
        ++n;
    return n;
}

static void testTickCount()
{
    const Clock::Duration step{1.0f / 60.0f};
    FixedTimestep t(step);

    t.advance(step * 3.5f);
    CHECK(drain(t) == 3);
    CHECK(std::fabs(t.alpha() - 0.5f) < 0.01f);   // reste d'une demi-étape, utilisé pour interpoler le rendu
    CHECK(t.frameDt().count() > 0.0f);
}

static void testAccumulatesAcrossFrames()
{
    const Clock::Duration step{1.0f / 60.0f};
    FixedTimestep t(step);

    t.advance(step * 0.4f);
    CHECK(drain(t) == 0);
    t.advance(step * 0.4f);
    CHECK(drain(t) == 0);
    t.advance(step * 0.4f);   // 1.2 étape cumulée
    CHECK(drain(t) == 1);
}

static void testSpiralOfDeathCap()
{
    const Clock::Duration step{1.0f / 60.0f};
    FixedTimestep t(step, Clock::Duration{0.25f});

    t.advance(Clock::Duration{10.0f});   // gel de 10 s : doit être plafonné à 0,25 s
    int n = drain(t);
    CHECK(n >= 14 && n <= 15);
    CHECK(t.frameDt().count() <= 0.25f);
}

static void testRealClockAdvance()
{
    FixedTimestep t(Clock::Duration{1.0f / 60.0f});

    t.advance();
    CHECK(t.frameDt().count() >= 0.0f);
}

int main()
{
    testTickCount();
    testAccumulatesAcrossFrames();
    testSpiralOfDeathCap();
    testRealClockAdvance();
    return TEST_MAIN_END();
}
