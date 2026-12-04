/*
** R-Type
** File description:
** ServerNetSystems
*/

#pragma once

#include "system/ISystem.hpp"
#include "NetServer.hpp"
#include "../GameLogic/gamelogic.hpp"

namespace rtype::server {

    /**
     * @brief Writes "[room 3] alex (P0) left (timeout)" to the log; also used by a room closing with events left.
     *
     * @param game Game of the room (for the room id).
     * @param event The Disconnected event.
     */
    void logLeave(const gamelogic &game, const NetEvent &event);

    /**
     * @brief Applies the network events of a room to its game (Phase::NetReceive).
     *
     * The events come from the room's inbox, filled by the RoomsSystem.
     * A connection creates the player's ship, a disconnection removes it and
     * a PlayerInput message updates the keys held by the player.
     */
    class NetReceiveSystem : public ISystem {
        public:
            /// @brief Builds the system of a room.
            /// @param server Server that answers the players.
            /// @param roomId Id of the room.
            /// @param generation Generation of the room.
            /// @param inbox Events of the room, filled by the RoomsSystem.
            /// @param game Game of the room.
            NetReceiveSystem(NetServer &server, uint32_t roomId, uint32_t generation, net::ThreadSafeQueue<NetEvent> &inbox, gamelogic &game);
            ~NetReceiveSystem() override = default;

            void update(Registry &registry, Clock::Duration dt) override;

        private:
            NetServer &_server;
            uint32_t _roomId;
            uint32_t _generation;
            net::ThreadSafeQueue<NetEvent> &_inbox;
            gamelogic &_game;
    };

    /**
     * @brief Sends the new entities, the destroyed ones and the positions
     * of the world to every client of a room (Phase::NetSend), and the
     * scores of the finished games to the accounts.
     */
    class NetSendSystem : public ISystem {
        public:
            /// @brief Builds the system of a room.
            /// @param server Server that sends the packets.
            /// @param roomId Id of the room.
            /// @param generation Generation of the room.
            /// @param game Game of the room.
            NetSendSystem(NetServer &server, uint32_t roomId, uint32_t generation, gamelogic &game);
            ~NetSendSystem() override = default;

            void update(Registry &registry, Clock::Duration dt) override;

        private:
            /// @brief Sends every living entity, split in chunks (WorldSyncMsg): the clients fix what they missed.
            /// @param registry ECS world of the room.
            void sendWorldSync(Registry &registry);

            NetServer &_server;
            uint32_t _roomId;
            uint32_t _generation;
            gamelogic &_game;
            uint32_t _tick = 0;
            // Last GameStatus sent: sent again only when it changes, or to make up for a loss.
            std::optional<protocol::GameStatusMsg> _lastStatus;
    };
}
