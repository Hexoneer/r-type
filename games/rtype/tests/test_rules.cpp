/*
** R-Type
** File description:
** test_rules
*/

// The rules a room is opened with (shared/rules/RuleSet.cpp, rules.json): their values, the difficulties, the values
// a client sends made valid, and how they travel (ConnectMsg::rules, RoomInfo::preset).
#include "rules/RuleSet.hpp"
#include "protocol/Messages.hpp"
#include "TestUtils.hpp"

#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>

using namespace rtype;
using rules::RuleSet;

static bool refused(const std::string &text)
{
    const std::filesystem::path path = std::filesystem::temp_directory_path() / "rtype_test_rules.json";

    std::ofstream(path, std::ios::trunc) << text;
    try {
        RuleSet::load(path.string());
    } catch (const std::runtime_error &) {
        std::filesystem::remove(path);
        return true;
    }
    std::filesystem::remove(path);
    return false;
}

static std::size_t indexOf(const RuleSet &set, const std::string &name)
{
    for (std::size_t i = 0; i < set.rules().size(); ++i)
        if (set.rules()[i].name == name)
            return i;
    throw std::runtime_error("no rule " + name);
}

int main()
{
    const RuleSet set = RuleSet::load(RTYPE_RULES_FILE);
    const std::size_t lives = indexOf(set, "lives");
    const std::size_t friendly = indexOf(set, "friendly_fire");
    const std::size_t monsters = indexOf(set, "monster_life");

    // The rules of the game: a number by steps, or a choice.
    CHECK(set.rules().size() >= 3 && set.rules().size() <= protocol::MAX_RULES);
    CHECK(set.rules()[lives].values.front() == 1 && set.rules()[lives].defaultValue == 3);
    CHECK(set.rules()[friendly].texts == (std::vector<std::string>{"OFF", "ON"}) && set.rules()[friendly].defaultValue == 0);
    CHECK(set.rules()[monsters].texts[set.rules()[monsters].indexOf(150).value()] == "150%");
    CHECK(!set.rules()[monsters].indexOf(110));

    // The difficulties: NORMAL is the defaults, the others change some rules only.
    CHECK(set.presets().size() == 3 && set.presetName(0) == "EASY" && set.presetName(protocol::CUSTOM_RULES) == "CUSTOM");
    const std::vector<uint16_t> defaults = set.defaults();
    const std::vector<uint16_t> hard = set.presetValues(2);

    CHECK(set.presetOf(defaults) == 1u && set.presetByte(defaults) == 1);
    CHECK(set.presetOf(hard) == 2u && hard[lives] == 2 && hard[friendly] == defaults[friendly]);
    CHECK(set.presetValues(99) == defaults);
    std::vector<uint16_t> custom = hard;

    custom[friendly] = 1;
    CHECK(!set.presetOf(custom) && set.presetByte(custom) == protocol::CUSTOM_RULES);
    CHECK(set.describe(hard) == "HARD" && set.describe(custom).rfind("CUSTOM (lives 2, friendly_fire ON", 0) == 0);

    // What a client sends: a value the rule cannot take, or a missing one, is the default; extra ones are dropped.
    std::vector<uint16_t> sent = {7, 9, 110};

    sent.resize(set.rules().size() + 3, 1);
    const std::vector<uint16_t> valid = set.sanitize(sent);

    CHECK(valid.size() == set.rules().size() && valid[lives] == 7 && valid[friendly] == defaults[friendly]);
    CHECK(valid[monsters] == defaults[monsters]);
    CHECK(set.sanitize({}) == defaults);
    CHECK(set.named(custom).at("friendly_fire") == 1 && set.named({}).at("lives") == 3);

    // A wrong file says what is wrong.
    CHECK(refused("{broken"));
    CHECK(refused(R"({"rules": [{"name": "a", "min": 5, "max": 1}]})"));
    CHECK(refused(R"({"rules": [{"name": "a", "min": 0, "max": 10, "step": 5, "default": 3}]})"));
    CHECK(refused(R"({"rules": [{"name": "a", "choices": []}]})"));
    CHECK(refused(R"({"rules": [{"name": "a", "choices": ["X"]}, {"name": "a", "choices": ["Y"]}]})"));
    CHECK(refused(R"({"rules": [{"name": "a", "choices": ["X"]}], "presets": [{"name": "P", "values": {"b": 0}}]})"));
    CHECK(refused(R"({"rules": [{"name": "a", "choices": ["X"]}], "presets": [{"name": "P", "values": {"a": 4}}]})"));
    CHECK(!refused(R"({"rules": [{"name": "a", "choices": ["X", "Y"], "default": 1}]})"));

    // On the network: the rules of a new room in its Connect, the difficulty of each room in the room list.
    {
        protocol::ConnectMsg connect(protocol::ANY_ROOM, 2, custom);
        protocol::BinaryWriter writer;

        connect.token = 42;
        connect.serialize(writer);
        protocol::BinaryReader reader(writer.getData().data(), writer.getData().size());
        const protocol::ConnectMsg read = protocol::ConnectMsg::deserialize(reader);

        CHECK(read.level == 2 && read.token == 42 && read.rules == custom);
        // A count of rules beyond the payload, or above MAX_RULES, is refused.
        std::vector<uint8_t> bytes = writer.getData();
        bytes[13] = static_cast<uint8_t>(custom.size() + 1);
        bool threw = false;
        try {
            protocol::BinaryReader bad(bytes.data(), bytes.size());
            protocol::ConnectMsg::deserialize(bad);
        } catch (const protocol::ProtocolError &) {
            threw = true;
        }
        CHECK(threw);
        threw = false;
        try {
            protocol::BinaryWriter tooMany;
            protocol::ConnectMsg(0, 0, std::vector<uint16_t>(protocol::MAX_RULES + 1, 0)).serialize(tooMany);
        } catch (const protocol::ProtocolError &) {
            threw = true;
        }
        CHECK(threw);
    }
    {
        protocol::RoomListMsg list({{1, 2, 0, 2}, {4, 1, 3, protocol::CUSTOM_RULES}});
        protocol::BinaryWriter writer;

        list.serialize(writer);
        CHECK(writer.getData().size() == 1 + 2 * protocol::ROOM_INFO_SIZE);
        protocol::BinaryReader reader(writer.getData().data(), writer.getData().size());
        CHECK(protocol::RoomListMsg::deserialize(reader).rooms == list.rooms);
        std::vector<uint8_t> bytes = writer.getData();
        bytes[1 + 6] = 40;   // the preset of the first room: neither a difficulty nor CUSTOM_RULES
        bool threw = false;
        try {
            protocol::BinaryReader bad(bytes.data(), bytes.size());
            protocol::RoomListMsg::deserialize(bad);
        } catch (const protocol::ProtocolError &) {
            threw = true;
        }
        CHECK(threw);
    }
    return TEST_MAIN_END();
}
