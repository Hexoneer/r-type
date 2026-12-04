/*
** RoomsSystem
** File description:
** RoomsSystem
*/

#include "RoomsSystem.hpp"
#include "GamePaths.hpp"
#include "GameRules.hpp"
#include "../Log.hpp"
#include "../scripting/GameBindings.hpp"

#include <chrono>
#include <stdexcept>
#include <iostream>
#include <thread>
#include <utility>

using rtype::server::NetEvent;

RoomsSystem::RoomsSystem(rtype::server::NetServer& server, uint16_t port)
    : _server(server), _port(port)
{
    for (const std::string& path : Scene::loadList(LEVEL_LIST_FILE)) {
        Scene level = Scene::load(path);

        // Checked once here, the same way as the rooms read them.
        sceneScripts(level, "logic", rtype::SCRIPTS_DIR);
        sceneScripts(level, "physics", std::string(rtype::SCRIPTS_DIR) + "/physics");
        _levels.push_back(std::move(level));
    }
    if (_levels.size() > rtype::protocol::MAX_LEVELS)
        throw std::runtime_error(std::string(LEVEL_LIST_FILE) + ": more than "
            + std::to_string(rtype::protocol::MAX_LEVELS) + " levels");
    _server.setLevelCount(static_cast<uint8_t>(_levels.size()));
    // Read again by each room: a wrong value stops the server here, not at the first room.
    const GameRules rules = GameRules::load("game.json");

    rtype::server::LogLine() << "[server] game.json: field " << rules.fieldWidth << "x" << rules.fieldHeight
                             << ", " << rules.lives << " lives";
    _ruleSet = rtype::rules::RuleSet::load(rtype::rules::RULES_FILE);
    _server.setRules(_ruleSet);
    rtype::server::LogLine() << "[server] " << rtype::rules::RULES_FILE << ": " << _ruleSet.rules().size() << " rules, "
                             << _ruleSet.presets().size() << " difficulties";
    for (std::size_t i = 0; i < _levels.size(); ++i)
        rtype::server::LogLine() << "[server] level " << i + 1 << ": \"" << _levels[i].name << "\" (" << _levels[i].path << ")";
}

void RoomsSystem::run()
{
    _server.start();
    rtype::server::LogLine() << "[server] listening on port " << _port;
    while (_running) {
        dispatch();
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}

void RoomsSystem::stop()
{
    _running = false;
}

void RoomsSystem::dispatch()
{
    while (std::optional<NetEvent> event = _server.poll()) {
        uint32_t id = event->roomId;

        auto room = _rooms.find(id);
        if (event->type == NetEvent::Type::RoomClosed) {
            if (room != _rooms.end() && room->second->generation() == event->generation) {
                _rooms.erase(room);
                rtype::server::LogLine() << "[room " << id << "] closed";
            }
            continue;
        }
        if (room == _rooms.end()) {
            // The level was checked by the NetServer against setLevelCount().
            // The rules were made valid by the NetServer (setRules()).
            room = _rooms.emplace(id, std::make_unique<Room>(_server, id, event->generation, _levels, event->level,
                                                             _ruleSet.named(event->rules))).first;
            rtype::server::LogLine() << "[room " << id << "] opened, level " << event->level + 1 << " ("
                                     << _levels.at(event->level).name << "), rules " << _ruleSet.describe(event->rules);
        }
        room->second->push(std::move(*event));
    }
}
