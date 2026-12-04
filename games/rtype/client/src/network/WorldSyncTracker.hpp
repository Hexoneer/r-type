/*
** R-Type
** File description:
** WorldSyncTracker
*/

#pragma once

#include "protocol/Messages.hpp"
#include <cstddef>
#include <cstdint>
#include <optional>
#include <unordered_map>
#include <vector>

namespace rtype::client {

    /**
     * @brief Puts the chunks of the WorldSync messages back together and compares each complete sync
     * with the entities the client shows.
     *
     * UDP reorders the packets: a spawn can arrive before a sync made earlier, a destroy before a sync
     * made before it. So a difference is fixed only once CONFIRMATIONS syncs in a row agree on it;
     * a real loss is then fixed within two syncs (5 to 10 seconds), a reordering never.
     */
    class WorldSyncTracker {
        public:
            /// Syncs in a row that must agree before an entity is added or removed.
            static constexpr uint8_t CONFIRMATIONS = 2;

            /// @brief What the client must change to match the server.
            class Fix {
            public:
                std::vector<protocol::EntitySpawnMsg> spawn;   ///< On the server, unknown to the client.
                std::vector<uint32_t> remove;                  ///< Shown by the client, gone from the server.
            };

            /// @brief Adds a chunk.
            /// @param chunk Chunk received; one of an older sync than the last complete one is dropped.
            /// @return Every entity of the sync once its last chunk arrives, nullopt before.
            std::optional<std::vector<protocol::EntitySpawnMsg>> add(const protocol::WorldSyncMsg &chunk);

            /// @brief Compares a complete sync with the entities of the client.
            /// @param world Entities of the sync (the result of add()).
            /// @param known Ids of the entities the client shows.
            /// @return The differences confirmed by CONFIRMATIONS syncs in a row.
            Fix reconcile(const std::vector<protocol::EntitySpawnMsg> &world, const std::vector<uint32_t> &known);

            /// @brief Forgets everything (the client left its room).
            void reset();

        private:
            bool _assembling = false;   // chunks of _tick are being received
            uint32_t _tick = 0;         // sync being put together
            std::vector<bool> _received;
            std::size_t _receivedCount = 0;
            std::vector<protocol::EntitySpawnMsg> _entities;
            std::optional<uint32_t> _lastComplete;   // tick of the last complete sync
            // Differences seen in the last syncs, by id: how many syncs in a row.
            std::unordered_map<uint32_t, uint8_t> _unknown;
            std::unordered_map<uint32_t, uint8_t> _missing;
    };
}
