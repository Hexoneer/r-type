/*
** R-Type
** File description:
** test_scoreboard
*/

// Best scores of the accounts (AccountStore) and the Scoreboard message that carries them.
#include "auth/AccountStore.hpp"
#include "protocol/Messages.hpp"
#include "TestUtils.hpp"

#include <filesystem>

using namespace rtype::protocol;
using rtype::server::AccountStore;

static std::vector<uint8_t> encode(const ScoreboardMsg &msg)
{
    BinaryWriter writer;

    msg.serialize(writer);
    return writer.getData();
}

static void testStore(const std::string &path)
{
    AccountStore store(path);

    store.load();
    CHECK(store.registerAccount("alice", "password1") == AuthResult::Ok);
    CHECK(store.registerAccount("bob", "password2") == AuthResult::Ok);
    CHECK(store.registerAccount("carol", "password3") == AuthResult::Ok);
    CHECK(store.registerAccount("dave", "password4") == AuthResult::Ok);

    // A record, a lower score, the same score, an unknown account.
    CHECK(store.submitScore("alice", 500));
    CHECK(!store.submitScore("alice", 300));
    CHECK(!store.submitScore("alice", 500));
    CHECK(store.submitScore("alice", 700));
    CHECK(!store.submitScore("nobody", 1000));
    CHECK(!store.submitScore("bob", 0));

    CHECK(store.submitScore("bob", 700));
    CHECK(store.submitScore("carol", 900));
    CHECK(store.submitScore("dave", 100));
    CHECK(store.ban("dave"));

    // Highest first, then by name; banned accounts and accounts without a score are left out.
    std::vector<std::pair<std::string, uint32_t>> top = store.topScores(10);
    CHECK(top.size() == 3);
    CHECK(top.size() == 3 && top[0] == std::make_pair(std::string("carol"), 900u));
    CHECK(top.size() == 3 && top[1] == std::make_pair(std::string("alice"), 700u));
    CHECK(top.size() == 3 && top[2] == std::make_pair(std::string("bob"), 700u));
    CHECK(store.topScores(2).size() == 2);
    CHECK(store.topScores(0).empty());

    // The records are saved: a new store reads them back.
    AccountStore reloaded(path);
    reloaded.load();
    CHECK(reloaded.topScores(10) == top);
}

static void testOldDatabase(const std::string &path)
{
    // An account written before the scoreboard has no "best_score": it is still valid.
    {
        std::ofstream file(path, std::ios::trunc);
        file << R"({"accounts": [{"username": "old_one", "salt": "00ff", "hash": ")"
             << std::string(rtype::server::SHA256_HEX_LENGTH, 'a') << R"(", "banned": false}]})";
    }
    AccountStore store(path);

    store.load();
    CHECK(store.topScores(10).empty());
    CHECK(store.submitScore("old_one", 42));
    CHECK(store.topScores(10).size() == 1);
}

static void testMessage()
{
    ScoreboardMsg board({{"carol", 900}, {"alice", 700}, {"bob_-9", 0xFFFFFFFF}});
    auto decoded = decode<ScoreboardMsg>(OpCode::Scoreboard, encode(board));

    CHECK(decoded && decoded->entries == board.entries);
    CHECK(decode<ScoreboardMsg>(OpCode::Scoreboard, encode(ScoreboardMsg())));

    // At most MAX_SCOREBOARD_ENTRIES entries, on both sides.
    std::vector<ScoreEntry> tooMany(MAX_SCOREBOARD_ENTRIES + 1, ScoreEntry{"alice", 1});
    bool refused = false;
    try {
        encode(ScoreboardMsg(tooMany));
    } catch (const ProtocolError &) {
        refused = true;
    }
    CHECK(refused);

    std::vector<uint8_t> bad = encode(ScoreboardMsg(std::vector<ScoreEntry>(MAX_SCOREBOARD_ENTRIES, ScoreEntry{"alice", 1})));
    bad[0] = MAX_SCOREBOARD_ENTRIES + 1;
    CHECK(!decode<ScoreboardMsg>(OpCode::Scoreboard, bad));

    // A count that does not match the entries, an invalid name.
    bad = encode(board);
    bad[0] = 4;
    CHECK(!decode<ScoreboardMsg>(OpCode::Scoreboard, bad));
    bad = encode(board);
    bad[2] = '!';
    CHECK(!decode<ScoreboardMsg>(OpCode::Scoreboard, bad));
    // "al": shorter than MIN_USERNAME_LENGTH.
    bad = {1, 2, 'a', 'l', 1, 0, 0, 0};
    CHECK(!decode<ScoreboardMsg>(OpCode::Scoreboard, bad));

    // No payload for the request.
    CHECK(hasNoPayload(OpCode::ScoreboardRequest));
    CHECK(!isReliable(OpCode::Scoreboard));
}

int main()
{
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "rtype_test_scoreboard";

    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    testStore((dir / "accounts.json").string());
    testOldDatabase((dir / "old_accounts.json").string());
    testMessage();
    std::filesystem::remove_all(dir);
    return TEST_MAIN_END();
}
