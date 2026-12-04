/*
** R-Type
** File description:
** test_velocity
*/

#include "Velocity.hpp"
#include "TestUtils.hpp"
#include <cmath>

static bool near(float a, float b) { return std::fabs(a - b) < 1e-4f; }

int main()
{
    Velocity v;
    v.speed = 100.f;
    CHECK(near(v.advance(0.5f), 50.f));
    v.step(1.f);   // nothing changes the speed
    CHECK(near(v.speed, 100.f));

    v.acceleration = 20.f;
    v.step(0.5f);
    CHECK(near(v.speed, 110.f));

    v.acceleration = 0.f;
    v.slow = 50.f;
    v.step(1.f);
    CHECK(near(v.speed, 60.f));
    v.step(10.f);   // never negative
    CHECK(near(v.speed, 0.f));

    Velocity g;
    g.gravity = 30.f;
    CHECK(near(g.fall(2.f), 60.f));
    CHECK(near(Velocity().fall(1.f), 0.f));
    return TEST_MAIN_END();
}
