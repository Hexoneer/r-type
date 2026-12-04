/*
** R-Type
** File description:
** test_script
*/

#include "ScriptSystem.hpp"
#include "TestUtils.hpp"
#include <filesystem>
#include <fstream>

static const std::filesystem::path kDir = std::filesystem::temp_directory_path() / "rtype_script_test";

static void writeScript(const char* name, const char* code)
{
    std::filesystem::create_directories(kDir);
    std::ofstream(kDir / (std::string(name) + ".py")) << code;
}

static const Clock::Duration kDt{0.3f};

static void testOnUpdateAndEngineModule()
{
    writeScript("mortal", R"(
import engine
class Mortal:
    def __init__(self, e):
        self.e = e
        self.t = 0.0
    def on_update(self, dt):
        self.t += dt
        if self.t >= 0.5:
            engine.destroy(self.e)
def create(e):
    return Mortal(e)
)");
    Registry r;
    ScriptSystem sys(kDir.string());
    EntityHandle e = r.createEntity();
    r.emplaceComponent<Script>(e, "mortal");

    sys.update(r, kDt);
    CHECK(r.isAlive(e));
    sys.update(r, kDt);          // 0.6 s >= 0.5 s : le script détruit son entité
    CHECK(!r.isAlive(e));
}

static void testScriptCanSpawn()
{
    writeScript("spawner", R"(
import engine
class Spawner:
    def __init__(self, e): pass
    def on_update(self, dt): engine.create_entity()
def create(e): return Spawner(e)
)");
    Registry r;
    ScriptSystem sys(kDir.string());
    r.emplaceComponent<Script>(r.createEntity(), "spawner");

    sys.update(r, kDt);
    sys.update(r, kDt);
    CHECK(r.entityCount() == 3);
}

static void testBrokenScriptsAreDisabled()
{
    writeScript("raises", R"(
class R:
    def on_update(self, dt): raise ValueError("boom")
def create(e): return R()
)");
    Registry r;
    ScriptSystem sys(kDir.string());
    EntityHandle missing = r.createEntity();
    EntityHandle raising = r.createEntity();
    r.emplaceComponent<Script>(missing, "does_not_exist");
    r.emplaceComponent<Script>(raising, "raises");

    sys.update(r, kDt);          // ne doit pas planter
    CHECK(r.getComponent<Script>(missing)->failed);
    CHECK(r.getComponent<Script>(raising)->failed);
    sys.update(r, kDt);
}

int main()
{
    testOnUpdateAndEngineModule();
    testScriptCanSpawn();
    testBrokenScriptsAreDisabled();
    return TEST_MAIN_END();
}
