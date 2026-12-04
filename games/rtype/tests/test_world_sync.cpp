/*
** R-Type
** File description:
** test_world_sync
*/

// WorldSync: the message, the chunks put back together and the differences fixed by the client.
#include "network/WorldSyncTracker.hpp"
#include "protocol/Messages.hpp"
#include "TestUtils.hpp"

using namespace rtype::protocol;
using rtype::client::WorldSyncTracker;

static WorldSyncMsg chunk(uint32_t tick, uint8_t index, uint8_t count, std::vector<EntitySpawnMsg> entities)
{
    WorldSyncMsg msg;

    msg.serverTick = tick;
    msg.chunkIndex = index;
    msg.chunkCount = count;
    msg.entities = std::move(entities);
    return msg;
}

static std::vector<uint8_t> encode(const WorldSyncMsg &msg)
{
    BinaryWriter writer;

    msg.serialize(writer);
    return writer.getData();
}

static void testMessage()
{
    WorldSyncMsg sent = chunk(600, 1, 3, {EntitySpawnMsg{7, 2, 10.5f, 20.f}, EntitySpawnMsg{9, 0, -1.f, 3.f}});
    std::vector<uint8_t> payload = encode(sent);

    CHECK(payload.size() == 8 + 2 * ENTITY_SPAWN_SIZE);
    std::optional<WorldSyncMsg> got = decode<WorldSyncMsg>(OpCode::WorldSync, payload);
    CHECK(got.has_value());
    CHECK(got->serverTick == 600);
    CHECK(got->chunkIndex == 1);
    CHECK(got->chunkCount == 3);
    CHECK(got->entities.size() == 2);
    CHECK(got->entities[0].entityId == 7 && got->entities[0].kind == 2 && got->entities[0].x == 10.5f);
    CHECK(got->entities[1].entityId == 9 && got->entities[1].y == 3.f);

    // A full chunk fits in one datagram.
    WorldSyncMsg full = chunk(1, 0, 1, std::vector<EntitySpawnMsg>(MAX_ENTITIES_PER_SYNC));
    CHECK(encode(full).size() <= MAX_PAYLOAD_SIZE);

    // Truncated, chunk out of range, too many entities: dropped or refused.
    payload.pop_back();
    CHECK(!decode<WorldSyncMsg>(OpCode::WorldSync, payload));
    std::vector<uint8_t> outOfRange = encode(chunk(1, 0, 1, {}));
    outOfRange[4] = 1;   // chunkIndex == chunkCount
    CHECK(!decode<WorldSyncMsg>(OpCode::WorldSync, outOfRange));
    bool thrown = false;
    try {
        full.entities.emplace_back();
        encode(full);
    } catch (const ProtocolError &) {
        thrown = true;
    }
    CHECK(thrown);
    CHECK(!isReliable(OpCode::WorldSync));
}

static void testChunks()
{
    WorldSyncTracker tracker;

    // Two chunks in any order, a duplicate ignored.
    CHECK(!tracker.add(chunk(300, 1, 2, {EntitySpawnMsg{2, 0, 0.f, 0.f}})));
    CHECK(!tracker.add(chunk(300, 1, 2, {EntitySpawnMsg{2, 0, 0.f, 0.f}})));
    auto world = tracker.add(chunk(300, 0, 2, {EntitySpawnMsg{1, 0, 0.f, 0.f}}));
    CHECK(world && world->size() == 2);

    // An older or the same sync once complete: dropped.
    CHECK(!tracker.add(chunk(300, 0, 1, {})));
    CHECK(!tracker.add(chunk(0, 0, 1, {})));

    // A sync that lost a chunk is replaced by the next one.
    CHECK(!tracker.add(chunk(600, 0, 2, {EntitySpawnMsg{1, 0, 0.f, 0.f}})));
    world = tracker.add(chunk(900, 0, 1, {EntitySpawnMsg{5, 0, 0.f, 0.f}}));
    CHECK(world && world->size() == 1 && (*world)[0].entityId == 5);
    // The late chunk of the dropped sync completes nothing.
    CHECK(!tracker.add(chunk(600, 1, 2, {})));

    // An empty world is a sync too (one empty chunk).
    world = tracker.add(chunk(1200, 0, 1, {}));
    CHECK(world && world->empty());
}

static void testReconcile()
{
    WorldSyncTracker tracker;
    const EntitySpawnMsg a{1, 0, 0.f, 0.f};
    const EntitySpawnMsg b{2, 0, 0.f, 0.f};

    // Missed spawn of b: fixed at the second sync that has it.
    WorldSyncTracker::Fix fix = tracker.reconcile({a, b}, {1});
    CHECK(fix.spawn.empty() && fix.remove.empty());
    fix = tracker.reconcile({a, b}, {1});
    CHECK(fix.spawn.size() == 1 && fix.spawn[0].entityId == 2);
    CHECK(fix.remove.empty());

    // Missed destroy of b (a ghost): removed at the second sync without it.
    fix = tracker.reconcile({a}, {1, 2});
    CHECK(fix.remove.empty());
    fix = tracker.reconcile({a}, {1, 2});
    CHECK(fix.remove.size() == 1 && fix.remove[0] == 2);

    // Reordering: b spawned just after a sync that arrives late; the next sync has it, nothing is removed.
    fix = tracker.reconcile({a}, {1, 2});
    CHECK(fix.remove.empty());
    fix = tracker.reconcile({a, b}, {1, 2});
    CHECK(fix.remove.empty() && fix.spawn.empty());
    fix = tracker.reconcile({a}, {1, 2});
    CHECK(fix.remove.empty());   // counted from 0 again

    // Reordering: b destroyed just after a sync that arrives late; it does not come back.
    tracker.reset();
    fix = tracker.reconcile({a, b}, {1});
    CHECK(fix.spawn.empty());
    fix = tracker.reconcile({a}, {1});
    CHECK(fix.spawn.empty() && fix.remove.empty());
    fix = tracker.reconcile({a, b}, {1});
    CHECK(fix.spawn.empty());   // counted from 0 again

    // Everything agrees: nothing to do.
    fix = tracker.reconcile({a}, {1});
    CHECK(fix.spawn.empty() && fix.remove.empty());
}

int main()
{
    testMessage();
    testChunks();
    testReconcile();
    return TEST_MAIN_END();
}
