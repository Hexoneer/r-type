/*
** R-Type
** File description:
** test_entity_looks
*/

// How the client shows each entity kind: the "sprite" of entities.json, by position in the file.
#include "network/EntityLooks.hpp"
#include "TestUtils.hpp"

#include <filesystem>
#include <fstream>
#include <stdexcept>

using rtype::client::EntityLook;
using rtype::client::EntityLooks;

static void write(const std::string &path, const std::string &content)
{
    std::ofstream(path, std::ios::trunc) << content;
}

template <typename F>
static bool throws(F &&f)
{
    try {
        f();
    } catch (const std::runtime_error &) {
        return true;
    }
    return false;
}

int main()
{
    // The entities of the game: every one is shown, the kinds in the order of the file.
    const EntityLooks game = EntityLooks::load(RTYPE_ENTITIES_FILE);
    const EntityLook *player = game.find(0);
    CHECK(player && player->name == "Player" && player->ship && player->rows == 5);
    CHECK(player && player->explosion == EntityLook::Explosion::Big);
    CHECK(game.isShip(0) && !game.isShip(1));
    const EntityLook *missile = game.find(1);
    CHECK(missile && missile->name == "Missile" && missile->fireSound == "shoot");
    CHECK(missile && missile->explosion == EntityLook::Explosion::None);
    for (rtype::protocol::EntityKind kind = 0; kind < 7; ++kind)
        CHECK(game.find(kind) != nullptr);
    CHECK(!game.find(200));

    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "rtype_test_entity_looks";
    std::filesystem::create_directories(dir);
    const std::string path = (dir / "entities.json").string();

    // Defaults; an entity without "sprite" keeps its kind but is not shown.
    write(path, R"({"entities": [
        {"name": "Hidden"},
        {"name": "Mob", "sprite": {"sheet": "s", "x": 1, "y": 2, "w": 3, "h": 4}}]})");
    const EntityLooks looks = EntityLooks::load(path);
    CHECK(!looks.find(0));
    const EntityLook *mob = looks.find(1);
    CHECK(mob && mob->sheet == "s" && mob->x == 1.f && mob->h == 4.f);
    CHECK(mob && mob->frames == 1 && mob->rows == 1 && mob->scale == 2.f && !mob->ship);
    CHECK(mob && mob->explosion == EntityLook::Explosion::Small && mob->fireSound.empty());
    CHECK(mob && mob->step == 3.f && mob->offsetX == 0.f && mob->offsetY == 0.f);

    // "step" apart frames; a sprite of another size than the hitbox is centered on it.
    write(path, R"({"entities": [{"name": "Boss",
        "components": {"Rigidbody2D": {"w": 90, "h": 40, "layer": "monster"}},
        "sprite": {"sheet": "s", "x": 0, "y": 0, "w": 50, "h": 25, "step": 60}}]})");
    const EntityLook *boss = EntityLooks::load(path).find(0);
    CHECK(boss && boss->step == 60.f);
    CHECK(boss && boss->offsetX == -5.f && boss->offsetY == -5.f);   // sprite 100x50 on a 90x40 hitbox

    // Invalid sprites: refused with the file and the entity.
    write(path, R"({"entities": [{"name": "Mob", "sprite": {"sheet": "s", "x": 1, "y": 2, "w": 3}}]})");
    CHECK(throws([&] { EntityLooks::load(path); }));
    write(path, R"({"entities": [{"name": "Mob", "sprite": {"sheet": "s", "x": 1, "y": 2, "w": 3, "h": 4, "explosion": "huge"}}]})");
    CHECK(throws([&] { EntityLooks::load(path); }));
    write(path, R"({"entities": [{"name": "Mob", "sprite": {"sheet": "s", "x": 1, "y": 2, "w": 3, "h": 4, "frames": 0}}]})");
    CHECK(throws([&] { EntityLooks::load(path); }));
    write(path, R"({"entities": [{"name": "Mob", "sprite": {"sheet": "s", "x": 1, "y": 2, "w": 3, "h": 4, "step": 0}}]})");
    CHECK(throws([&] { EntityLooks::load(path); }));
    write(path, "{ not json");
    CHECK(throws([&] { EntityLooks::load(path); }));
    CHECK(throws([&] { EntityLooks::load((dir / "missing.json").string()); }));

    std::filesystem::remove_all(dir);
    return TEST_MAIN_END();
}
