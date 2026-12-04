/*
** R-Type
** File description:
** test_levels
*/

// Level selection: the level carried by Connect, ConnectAck and RoomList, and the level list.
#include "protocol/Messages.hpp"
#include "system/Scene.hpp"
#include "TestUtils.hpp"

#include <filesystem>
#include <fstream>
#include <stdexcept>

using namespace rtype::protocol;

template <typename Msg>
static std::vector<uint8_t> encode(const Msg &msg)
{
    BinaryWriter writer;

    msg.serialize(writer);
    return writer.getData();
}

template <typename Msg>
static std::optional<Msg> roundTrip(const Msg &msg)
{
    return decode<Msg>(Msg::opcode, encode(msg));
}

template <typename F>
static bool throws(F &&f)
{
    try {
        f();
    } catch (const std::exception &) {
        return true;
    }
    return false;
}

int main()
{
    // Connect: the room and the level it opens.
    ConnectMsg connect(ANY_ROOM, 1);
    connect.token = 42;
    std::optional<ConnectMsg> c = roundTrip(connect);
    CHECK(c && c->roomId == ANY_ROOM && c->level == 1 && c->token == 42);
    CHECK(throws([] { encode(ConnectMsg(0, MAX_LEVELS)); }));
    std::vector<uint8_t> bad = encode(ConnectMsg(0, 0));
    bad[4] = MAX_LEVELS;   // after the u32 room id
    CHECK(!decode<ConnectMsg>(ConnectMsg::opcode, bad));

    // ConnectAck: the level of the room joined.
    std::optional<ConnectAckMsg> ack = roundTrip(ConnectAckMsg(3, 2, 1));
    CHECK(ack && ack->roomId == 3 && ack->playerId == 2 && ack->level == 1);
    bad = encode(ConnectAckMsg(3, 2, 1));
    bad[5] = MAX_LEVELS;   // after the u32 room id and the u8 player id
    CHECK(!decode<ConnectAckMsg>(ConnectAckMsg::opcode, bad));

    // RoomList: each room with its level.
    RoomListMsg list({{0, 2, 0}, {5, 4, 1}});
    std::optional<RoomListMsg> l = roundTrip(list);
    CHECK(l && l->rooms == list.rooms);
    CHECK(encode(list).size() == 1 + 2 * ROOM_INFO_SIZE);
    CHECK(throws([] { encode(RoomListMsg({{0, 1, MAX_LEVELS}})); }));

    // GameStatus: the life of the boss (0 without one, up to 100 percent).
    GameStatusMsg status;
    status.boss = 37;
    std::optional<GameStatusMsg> st = roundTrip(status);
    CHECK(st && st->boss == 37 && *st == status);
    status.boss = 101;
    CHECK(throws([&status] { encode(status); }));

    // LevelChange: the next level of the room, reliable; Finished: the game is won.
    std::optional<LevelChangeMsg> change = roundTrip(LevelChangeMsg(3));
    CHECK(change && change->level == 3);
    CHECK(isReliable(OpCode::LevelChange));
    CHECK(throws([] { encode(LevelChangeMsg(MAX_LEVELS)); }));
    std::optional<KickedMsg> won = roundTrip(KickedMsg(KickReason::Finished));
    CHECK(won && won->reason == KickReason::Finished);

    // InvalidLevel is a valid refusal.
    std::optional<ConnectRefusedMsg> refused = roundTrip(ConnectRefusedMsg(RefuseReason::InvalidLevel));
    CHECK(refused && refused->reason == RefuseReason::InvalidLevel);

    // The level list: the paths, in their order; required and not empty.
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "rtype_test_levels";
    std::filesystem::create_directories(dir);
    const std::string path = (dir / "levels.json").string();

    std::ofstream(path, std::ios::trunc) << R"({"scenes": ["scenes/level1.json", "scenes/level2.json"]})";
    CHECK(Scene::loadList(path) == (std::vector<std::string>{"scenes/level1.json", "scenes/level2.json"}));
    std::ofstream(path, std::ios::trunc) << R"({"scenes": []})";
    CHECK(throws([&] { Scene::loadList(path); }));
    std::ofstream(path, std::ios::trunc) << R"({"levels": ["scenes/level1.json"]})";
    CHECK(throws([&] { Scene::loadList(path); }));
    CHECK(throws([&] { Scene::loadList((dir / "missing.json").string()); }));
    std::filesystem::remove_all(dir);

    // The level list of the game: every scene of it can be read, and the monsters of its waves are
    // monsters of entities.json with a sprite (a wrong name would only fail when its wave comes).
    std::ifstream entitiesFile(std::string(RTYPE_SOURCE_DIR) + "/entities.json");
    const nlohmann::json entities = nlohmann::json::parse(entitiesFile)["entities"];
    auto isShownMonster = [&entities](const std::string &name) {
        for (const nlohmann::json &entity : entities)
            if (entity["name"] == name)
                return entity["components"]["Rigidbody2D"]["layer"] == "monster" && entity.contains("sprite");
        return false;
    };
    const std::vector<std::string> levels = Scene::loadList(RTYPE_LEVEL_LIST);
    CHECK(levels.size() == 8);
    for (const std::string &level : levels) {
        const Scene scene = Scene::load(std::string(RTYPE_SOURCE_DIR) + "/" + level);

        CHECK(!scene.name.empty());
        for (const nlohmann::json &monster : scene.data["waves"]["monsters"]) {
            if (!isShownMonster(monster["name"].get<std::string>())) {
                std::fprintf(stderr, "%s: unknown monster %s\n", level.c_str(), monster["name"].dump().c_str());
                CHECK(false);
            }
        }
    }
    return TEST_MAIN_END();
}
