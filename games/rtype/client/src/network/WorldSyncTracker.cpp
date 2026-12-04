/*
** R-Type
** File description:
** WorldSyncTracker
*/

#include "WorldSyncTracker.hpp"
#include "Reliability.hpp"
#include <unordered_set>
#include <utility>

namespace rtype::client {

    std::optional<std::vector<protocol::EntitySpawnMsg>> WorldSyncTracker::add(const protocol::WorldSyncMsg &chunk)
    {
        // A sync made before the last complete one would undo what came since.
        if (_lastComplete && !net::isNewerSequence(chunk.serverTick, *_lastComplete))
            return std::nullopt;
        if (!_assembling || chunk.serverTick != _tick) {
            // A late chunk of an older sync than the one being put together.
            if (_assembling && net::isNewerSequence(_tick, chunk.serverTick))
                return std::nullopt;
            // A newer sync: the one being put together lost a chunk, it is dropped.
            _assembling = true;
            _tick = chunk.serverTick;
            _received.assign(chunk.chunkCount, false);
            _receivedCount = 0;
            _entities.clear();
        }
        if (chunk.chunkCount != _received.size() || chunk.chunkIndex >= _received.size() || _received[chunk.chunkIndex])
            return std::nullopt;
        _received[chunk.chunkIndex] = true;
        ++_receivedCount;
        _entities.insert(_entities.end(), chunk.entities.begin(), chunk.entities.end());
        if (_receivedCount != _received.size())
            return std::nullopt;
        _assembling = false;
        _lastComplete = _tick;
        return std::exchange(_entities, {});
    }

    WorldSyncTracker::Fix WorldSyncTracker::reconcile(const std::vector<protocol::EntitySpawnMsg> &world,
                                                      const std::vector<uint32_t> &known)
    {
        const std::unordered_set<uint32_t> knownIds(known.begin(), known.end());
        std::unordered_set<uint32_t> worldIds;
        std::unordered_map<uint32_t, uint8_t> unknown;
        std::unordered_map<uint32_t, uint8_t> missing;
        Fix fix;

        // A difference not seen again in this sync starts over from 0 (it is not in the new maps).
        for (const protocol::EntitySpawnMsg &entity : world) {
            worldIds.insert(entity.entityId);
            if (knownIds.count(entity.entityId))
                continue;
            const uint8_t seen = static_cast<uint8_t>(_unknown[entity.entityId] + 1);

            if (seen >= CONFIRMATIONS)
                fix.spawn.push_back(entity);
            else
                unknown[entity.entityId] = seen;
        }
        for (uint32_t id : known) {
            if (worldIds.count(id))
                continue;
            const uint8_t seen = static_cast<uint8_t>(_missing[id] + 1);

            if (seen >= CONFIRMATIONS)
                fix.remove.push_back(id);
            else
                missing[id] = seen;
        }
        _unknown = std::move(unknown);
        _missing = std::move(missing);
        return fix;
    }

    void WorldSyncTracker::reset()
    {
        *this = WorldSyncTracker{};
    }
}
