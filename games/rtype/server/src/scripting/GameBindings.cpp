/*
** R-Type
** File description:
** GameBindings
*/

// Python module `game`: the rules and the state of a game (players, spawns, score).
// Same lifetime rules as the module `rtype`: nothing returned here may be kept.
#ifdef RTYPE_SCRIPTING

#include "GameBindings.hpp"
#include "ScriptSystem.hpp"
#include <pybind11/embed.h>
#include <pybind11/stl.h>
#include <algorithm>
#include <filesystem>
#include <stdexcept>
#include <tuple>
#include <vector>

namespace py = pybind11;

namespace {
    thread_local gamelogic* g_game = nullptr;
    thread_local CollisionSystem* g_collisions = nullptr;
}

void GameBindingSystem::update(Registry&, Clock::Duration)
{
    g_game = &_game;
    g_collisions = _collisions;
}

gamelogic& GameBindingSystem::game()
{
    if (!g_game)
        throw std::runtime_error("no game available: GameBindingSystem has not run on this thread");
    return *g_game;
}

std::vector<std::string> sceneScripts(const Scene& scene, const std::string& group, const std::string& dir)
{
    if (!scene.data.contains("scripts") || !scene.data["scripts"].contains(group))
        return {};
    std::vector<std::string> out;

    try {
        out = scene.data["scripts"][group].get<std::vector<std::string>>();
    } catch (const nlohmann::json::exception&) {
        throw std::runtime_error("scene \"" + scene.name + "\": \"scripts\" \"" + group + "\" must be a list of names");
    }
    for (const std::string& script : out) {
        if (!std::filesystem::is_regular_file(std::filesystem::path(dir) / (script + ".py")))
            throw std::runtime_error("scene \"" + scene.name + "\": no script " + dir + "/" + script + ".py");
    }
    return out;
}

CollisionSystem& GameBindingSystem::collisions()
{
    if (!g_collisions)
        throw std::runtime_error("no collision system available: only the scripts of the physics group can use it");
    return *g_collisions;
}

PYBIND11_EMBEDDED_MODULE(game, m)
{
    using rtype::protocol::MAX_PLAYERS;
    using namespace rtype::protocol;

    py::module_::import("engine");   // registers the Entity type used below

    m.attr("MAX_PLAYERS") = int(MAX_PLAYERS);
    m.attr("KEY_UP") = int(KEY_UP);
    m.attr("KEY_DOWN") = int(KEY_DOWN);
    m.attr("KEY_LEFT") = int(KEY_LEFT);
    m.attr("KEY_RIGHT") = int(KEY_RIGHT);
    m.attr("KEY_SHOOT") = int(KEY_SHOOT);
    // The rules of game.json, read from the game of the room that runs the script (module __getattr__):
    // game.FIELD_WIDTH, game.FIELD_HEIGHT, game.LIVES, game.INVINCIBILITY, game.RESPAWN_DELAY, game.SPAWN_PROTECTION.
    m.def("__getattr__", [](const std::string& name) -> py::object {
        const GameRules& rules = GameBindingSystem::game().rules();

        if (name == "FIELD_WIDTH")
            return py::float_(rules.fieldWidth);
        if (name == "FIELD_HEIGHT")
            return py::float_(rules.fieldHeight);
        if (name == "LIVES")
            return py::int_(GameBindingSystem::game().startLives());
        if (name == "INVINCIBILITY")
            return py::float_(rules.invincibility);
        if (name == "RESPAWN_DELAY")
            return py::float_(rules.respawnDelay);
        if (name == "SPAWN_PROTECTION")
            return py::float_(rules.spawnProtection);
        throw py::attribute_error("module 'game' has no attribute '" + name + "'");
    });

    auto reg = []() -> Registry& { return ScriptSystem::registry(); };
    auto id = [](int playerId) { return static_cast<uint8_t>(playerId); };

    // Server log tagged with the room, instead of print(): "[room 3] wave 2".
    m.def("log", [](const std::string& message) { GameBindingSystem::game().log(message); });
    // Scene file of the level of the room (scenes/level1.json): its "waves" drive scripts/wave_system.py.
    m.def("scene_path", [] { return GameBindingSystem::game().sceneFile(); });
    m.def("has_players", [] { return GameBindingSystem::game().hasPlayers(); });
    m.def("is_game_over", [] { return GameBindingSystem::game().isGameOver(); });
    m.def("round", [] { return GameBindingSystem::game().round(); });
    m.def("restart", [reg] { GameBindingSystem::game().restart(reg()); });

    m.def("connected", [id](int p) { return GameBindingSystem::game().connected(id(p)); });
    m.def("lives", [id](int p) { return GameBindingSystem::game().lives(id(p)); });
    m.def("keys", [id](int p) { return int(GameBindingSystem::game().keys(id(p))); });
    m.def("score", [id](int p) { return GameBindingSystem::game().score(id(p)); });
    m.def("add_score", [id](int p, unsigned points) { GameBindingSystem::game().addScore(id(p), points); });
    m.def("player", [id](int p) { return GameBindingSystem::game().player(id(p)); });
    m.def("player_of", [](EntityHandle h) { return GameBindingSystem::game().playerOf(h); });

    m.def("set_lives", [id](int p, int lives) { GameBindingSystem::game().setLives(id(p), lives); });
    // Cheats typed by the admins since the last call: [(player, "name args"), ...].
    m.def("take_cheats", [] { return GameBindingSystem::game().takeCheats(); });
    // Chat line shown to one player only (the answer to a cheat).
    m.def("say", [id](int p, const std::string& text) { GameBindingSystem::game().say(id(p), text); });
    // Numbers shared by the scripts of this room only (module globals are shared by every room).
    m.def("value", [](const std::string& name) { return GameBindingSystem::game().value(name); });
    // A rule the room was opened with (rules.json: "friendly_fire", "monster_life"...); error for an unknown one.
    m.def("rule", [](const std::string& name) {
        const std::optional<int> value = GameBindingSystem::game().rule(name);

        if (!value)
            throw py::key_error("no rule \"" + name + "\" in rules.json");
        return *value;
    });
    m.def("set_value", [](const std::string& name, float v) { GameBindingSystem::game().setValue(name, v); });
    // The boss is beaten: the room goes on with the next level, or the game is won after the last one.
    m.def("level_done", [] { GameBindingSystem::game().levelDone(); });
    // Life of the boss in percent (1 to 100), 0 without a boss: the bar shown by the clients.
    m.def("set_boss_life", [](int percent) { GameBindingSystem::game().setBossLife(percent); });

    m.def("respawn_timer", [id](int p) { return GameBindingSystem::game().respawnTimer(id(p)); });
    m.def("set_respawn_timer", [id](int p, float v) { GameBindingSystem::game().respawnTimer(id(p)) = v; });
    m.def("cooldown", [id](int p) { return GameBindingSystem::game().cooldown(id(p)); });
    m.def("set_cooldown", [id](int p, float v) { GameBindingSystem::game().cooldown(id(p)) = v; });
    m.def("kill_player", [reg, id](int p) { GameBindingSystem::game().killPlayer(reg(), id(p)); });
    m.def("respawn_player", [reg, id](int p) { GameBindingSystem::game().respawnPlayer(reg(), id(p)); });

    m.def("entity_size", [](const std::string& name) { return GameBindingSystem::game().entitySize(name); });
    // Number of a layer of entities.json ("monster"), the Body.layer of its entities; error if unknown.
    m.def("layer", [](const std::string& name) { return GameBindingSystem::game().layer(name); });
    m.def("spawn_mob", [reg](float x, float y) { GameBindingSystem::game().spawnMob(reg(), x, y); });
    // Monster by its name in entities.json; False for an unknown name.
    m.def("spawn_monster", [reg](const std::string& name, float x, float y) {
        return GameBindingSystem::game().spawnMonster(reg(), name, x, y);
    });
    // Name in entities.json of an entity ("Swooper"...), None if it is not sent to the clients.
    m.def("entity_name", [reg](EntityHandle h) { return GameBindingSystem::game().nameOf(reg(), h); });
    // Any entity of entities.json at (x, y), announced to the clients: its handle. Error for an unknown name.
    m.def("spawn", [reg](const std::string& name, float x, float y) { return GameBindingSystem::game().spawnEntity(reg(), name, x, y); });
    m.def("spawn_missile", [reg, id](int p, float x, float y) { GameBindingSystem::game().spawnMissile(reg(), id(p), x, y); });
    // Any shot of entities.json fired by player p (the lasers): its handle, its points go to p.
    m.def("spawn_shot", [reg, id](int p, const std::string& name, float x, float y) {
        return GameBindingSystem::game().spawnShot(reg(), id(p), name, x, y);
    });
    // The handle of the missile: the script that fires it gives it its direction.
    m.def("spawn_enemy_missile", [reg](float x, float y) { return GameBindingSystem::game().spawnEnemyMissile(reg(), x, y); });
    // The collisions found by the CollisionSystem during the current tick: (a, b, layer_a, layer_b),
    // the layer of a being lower than or equal to the one of b.
    m.def("collisions", [] {
        std::vector<std::tuple<EntityHandle, EntityHandle, int, int>> out;

        for (const CollisionEvent& e : GameBindingSystem::collisions().collisions())
            out.emplace_back(e.a, e.b, e.layerA, e.layerB);
        return out;
    });
    m.def("allow_collision", [](int layerA, int layerB) { GameBindingSystem::collisions().allow(layerA, layerB); });
    m.def("destroy", [reg](EntityHandle h) { GameBindingSystem::game().destroy(reg(), h); });
}

#endif
