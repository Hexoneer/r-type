/*
** R-Type
** File description:
** test_script_life
*/

// scripts/life_system.py (LifeSystem in Python) against the real Life component of the server.
#include "ScriptSystem.hpp"
#include "components/Life.hpp"
#include "TestUtils.hpp"

static const Clock::Duration kDt{0.25f};

int main()
{
    Registry r;
    ScriptSystem sys(RTYPE_SCRIPTS_DIR);
    EntityHandle runner = r.createEntity();
    EntityHandle ship = r.createEntity();
    EntityHandle other = r.createEntity();

    r.emplaceComponent<Script>(runner, "life_system");
    r.emplaceComponent<Life>(ship, 3)->invincible = 1.f;
    r.emplaceComponent<Life>(other, 5);

    sys.update(r, kDt);
    CHECK(r.getComponent<Life>(ship)->invincible == 0.75f);
    CHECK(r.getComponent<Life>(other)->invincible == 0.f);   // jamais négatif
    CHECK(r.getComponent<Life>(ship)->hp == 3);

    for (int i = 0; i < 5; ++i)
        sys.update(r, kDt);
    CHECK(r.getComponent<Life>(ship)->invincible == 0.f);
    CHECK(!r.getComponent<Script>(runner)->failed);
    return TEST_MAIN_END();
}
