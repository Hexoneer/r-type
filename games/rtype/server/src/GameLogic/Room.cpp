/*
** Room
** File description:
** Room
*/

#include "Room.hpp"
#include "GamePaths.hpp"
#include "CollisionSystem.hpp"
#include "ScriptSystem.hpp"
#include "system/PauseSystem.hpp"
#include "../scripting/GameBindings.hpp"
#include "../network/ServerNetSystems.hpp"

#include <chrono>
#include <utility>

namespace {
    const char *const SCRIPTS_DIR = rtype::SCRIPTS_DIR;
    const char *const PHYSICS_GROUP = "physics";
}

using rtype::server::NetReceiveSystem;
using rtype::server::NetSendSystem;

Room::Room(rtype::server::NetServer& server, uint32_t id, uint32_t generation, const std::vector<Scene>& levels, uint8_t level,
           const std::unordered_map<std::string, int>& rules)
    : _server(server), _id(id), _generation(generation), _levels(levels), _level(level)
{
    Scheduler &scheduler = _engine.scheduler();

    _game.setRoomId(_id);
    _game.setRoomRules(rules);
    _game.setSceneFile(_levels.at(_level).path);   // read again by the scripts (game.scene_path())

    // The game rules are written in Python, listed by the level scene ("scripts"). Its "logic" ones (modules of
    // scripts/) run in Phase::Logic; its "physics" ones (scripts/physics/) run in Phase::Physics, right after the
    // CollisionSystem, so they read the collisions of the current tick. In the order of the scene file, each
    // one through an entity holding its Script.
    GameBindingSystem& bindings = scheduler.add<GameBindingSystem>(Phase::Logic, _game);
    ScriptSystem& logicScripts = scheduler.add<ScriptSystem>(Phase::Logic);

    CollisionSystem& collisions = scheduler.add<CollisionSystem>(Phase::Physics);

    // The pairs of layers that collide come from entities.json ("collisions"); what a hit does is scripted.
    physics::allowCollisions(collisions, _game.entities());
    bindings.setCollisions(collisions);
    ScriptSystem& physicsScripts = scheduler.add<ScriptSystem>(Phase::Physics, SCRIPTS_DIR, PHYSICS_GROUP);
    addScripts(_levels.at(_level));

    scheduler.add<NetReceiveSystem>(Phase::NetReceive, server, _id, _generation, _inbox, _game);
    // Right after the inputs (KEY_PAUSE): while a player has the pause screen open, the rules stop for the whole
    // room (nothing moves, no timer runs). The network goes on: the chat, the arrivals and the end of the pause.
    scheduler.add<PauseSystem>(Phase::NetReceive, scheduler, [this]() { return _game.paused(); },
                               std::vector<const ISystem*>{&bindings, &logicScripts, &collisions, &physicsScripts});
    scheduler.add<NetSendSystem>(Phase::NetSend, server, _id, _generation, _game);

    _thread = std::thread(&Room::loop, this);
}

Room::~Room()
{
    _running = false;
    _thread.join();
    // The last player's departure closes the room before its thread reads it: its score is kept here.
    while (std::optional<rtype::server::NetEvent> event = _inbox.tryPop()) {
        if (event->type == rtype::server::NetEvent::Type::Disconnected) {
            rtype::server::logLeave(_game, *event);
            _game.removePlayer(_engine.registry(), event->playerId);
        }
    }
    for (const auto& [username, score] : _game.takeFinishedScores())
        _server.submitScore(username, score);
}

void Room::push(rtype::server::NetEvent event)
{
    _inbox.push(std::move(event));
}

void Room::loop()
{
    while (_running) {
        _engine.step();
        // Between two steps: no system runs while the scripts and the world change.
        if (_game.takeLevelDone())
            nextLevel();
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}

void Room::addScripts(const Scene& level)
{
    Registry& registry = _engine.registry();
    const std::string physicsDir = std::string(SCRIPTS_DIR) + "/" + PHYSICS_GROUP;

    for (const std::string& script : sceneScripts(level, "logic", SCRIPTS_DIR))
        registry.emplaceComponent<Script>(registry.createEntity(), script);
    for (const std::string& script : sceneScripts(level, PHYSICS_GROUP, physicsDir))
        registry.emplaceComponent<Script>(registry.createEntity(), "physics." + script, PHYSICS_GROUP);
}

void Room::nextLevel()
{
    if (static_cast<std::size_t>(_level) + 1 >= _levels.size()) {
        _game.log("last level beaten: the game is won");
        // The players leave with a Kicked (Finished): their scores are kept like on any departure.
        _server.finishRoom(_id, _generation);
        return;
    }
    Registry& registry = _engine.registry();

    ++_level;
    // The scripts of the level that ends go with their state; those of the next one start fresh.
    for (EntityHandle h : registry.getEntitiesWith({typeid(Script)}))
        registry.destroyEntity(h);
    _game.nextLevel(registry, _levels[_level].path);
    addScripts(_levels[_level]);
    _server.setRoomLevel(_id, _generation, _level);
    _game.log("level " + std::to_string(_level + 1) + " (" + _levels[_level].name + ")");
}
