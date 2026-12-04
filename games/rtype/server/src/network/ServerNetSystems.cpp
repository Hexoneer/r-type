/*
** R-Type
** File description:
** ServerNetSystems
*/

#include "ServerNetSystems.hpp"
#include <algorithm>
#include <cstdint>
#include <iostream>

namespace rtype::server {

    namespace {
        const char *reasonToString(protocol::LeaveReason reason)
        {
            return reason == protocol::LeaveReason::Timeout ? "timeout" : "quit";
        }
    }

    void logLeave(const gamelogic &game, const NetEvent &event)
    {
        game.log(event.username + " (P" + std::to_string(event.playerId) + ") left ("
                 + reasonToString(event.reason) + ")");
    }

    NetReceiveSystem::NetReceiveSystem(NetServer &server, uint32_t roomId, uint32_t generation, net::ThreadSafeQueue<NetEvent> &inbox, gamelogic &game)
        : _server(server), _roomId(roomId), _generation(generation), _inbox(inbox), _game(game)
    {
    }

    void NetReceiveSystem::update(Registry &registry, Clock::Duration)
    {
        while (std::optional<NetEvent> event = _inbox.tryPop()) {

            switch (event->type) {
                case NetEvent::Type::Connected:
                    _game.log(event->username + " (P" + std::to_string(event->playerId) + ") connected");
                    for (const protocol::EntitySpawnMsg &spawn : _game.snapshot(registry))
                        _server.sendTo(_roomId, _generation, event->playerId, spawn);
                    _game.addPlayer(registry, event->playerId, event->username);
                    break;
                case NetEvent::Type::Disconnected:
                    logLeave(_game, *event);
                    _game.removePlayer(registry, event->playerId);
                    break;
                case NetEvent::Type::Message:
                    if (auto input = event->decode<protocol::PlayerInputMsg>())
                        _game.setInput(event->playerId, input->keys);
                    else if (auto cheat = event->decode<protocol::CheatSendMsg>())
                        _game.queueCheat(event->playerId, cheat->text);
                    break;
                case NetEvent::Type::RoomClosed:
                    break;
            }
        }
    }

    NetSendSystem::NetSendSystem(NetServer &server, uint32_t roomId, uint32_t generation, gamelogic &game)
        : _server(server), _roomId(roomId), _generation(generation), _game(game)
    {
    }

    void NetSendSystem::update(Registry &registry, Clock::Duration)
    {
        ++_tick;
        for (uint32_t id : _game.takeDestroyed())
            _server.broadcast(_roomId, _generation, protocol::EntityDestroyMsg{id});
        for (const protocol::EntitySpawnMsg &spawn : _game.takeSpawned())
            _server.broadcast(_roomId, _generation, spawn);
        // Computed here, by the server: a client never sends its score.
        for (const auto &[username, score] : _game.takeFinishedScores())
            _server.submitScore(username, score);

        for (const auto &[playerId, text] : _game.takeSays())
            _server.sendTo(_roomId, _generation, playerId, protocol::ChatMessageMsg("", text));

        protocol::GameStatusMsg status = _game.status();

        if (status != _lastStatus || _tick % protocol::GAME_STATUS_RESEND_TICKS == 0) {
            _server.broadcast(_roomId, _generation, status);
            _lastStatus = std::move(status);
        }

        // After the spawns and destroys of the tick: the sync agrees with them.
        if (_tick % protocol::WORLD_SYNC_INTERVAL_TICKS == 0)
            sendWorldSync(registry);

        if (_tick % protocol::SNAPSHOT_INTERVAL_TICKS != 0)
            return;
        std::vector<protocol::EntityState> states = _game.states(registry);

        for (std::size_t i = 0; i < states.size(); i += protocol::MAX_ENTITIES_PER_UPDATE) {
            std::size_t end = std::min(states.size(), i + protocol::MAX_ENTITIES_PER_UPDATE);
            protocol::EntityUpdateMsg update;

            update.serverTick = _tick;
            update.entities.assign(states.begin() + static_cast<std::ptrdiff_t>(i),
                                   states.begin() + static_cast<std::ptrdiff_t>(end));
            _server.broadcast(_roomId, _generation, update);
        }
    }

    void NetSendSystem::sendWorldSync(Registry &registry)
    {
        std::vector<protocol::EntitySpawnMsg> entities = _game.snapshot(registry);
        // One chunk at least: an empty world must also reach the clients, to remove what they still show.
        const std::size_t count = std::max<std::size_t>(1,
            (entities.size() + protocol::MAX_ENTITIES_PER_SYNC - 1) / protocol::MAX_ENTITIES_PER_SYNC);

        if (count > UINT8_MAX)
            return;   // too big for one sync (over 20000 entities): the reliable spawns and destroys still apply
        for (std::size_t chunk = 0; chunk < count; ++chunk) {
            const std::size_t begin = chunk * protocol::MAX_ENTITIES_PER_SYNC;
            const std::size_t end = std::min(entities.size(), begin + protocol::MAX_ENTITIES_PER_SYNC);
            protocol::WorldSyncMsg sync;

            sync.serverTick = _tick;
            sync.chunkIndex = static_cast<uint8_t>(chunk);
            sync.chunkCount = static_cast<uint8_t>(count);
            sync.entities.assign(entities.begin() + static_cast<std::ptrdiff_t>(begin),
                                 entities.begin() + static_cast<std::ptrdiff_t>(end));
            _server.broadcast(_roomId, _generation, sync);
        }
    }
}
