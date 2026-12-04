/*
** R-Type
** File description:
** test_visuals
*/

// What the client draws around the entities: visuals.json.
#include "Visuals/Visuals.hpp"
#include "TestUtils.hpp"

#include <filesystem>
#include <fstream>
#include <stdexcept>

using rtype::client::Visuals;

static void write(const std::string &path, const std::string &content)
{
    std::ofstream(path, std::ios::trunc) << content;
}

template <typename F>
static bool throws(F &&f)
{
    try {
        f();
    } catch (const std::runtime_error &) {
        return true;
    }
    return false;
}

int main()
{
    // The file of the game.
    const Visuals game = Visuals::load(RTYPE_VISUALS_FILE);
    CHECK(game.font == "Audiowide-Regular");
    CHECK(game.self[0] == 255 && game.self[1] == 220 && game.self[2] == 60);
    CHECK(game.smallExplosion.sheet == "r-typesheet44" && game.smallExplosion.frames.size() == 6);
    CHECK(game.smallExplosion.frames[1].x == 162.f && game.smallExplosion.sound == "explosion");
    CHECK(game.bigExplosion.frames.size() == 8 && game.bigExplosion.sound == "explosion_big");
    CHECK(game.stars.size() == 3 && game.stars[0].count == 70 && game.starLayer == -1);
    CHECK(game.ownShotVolume == 0.5f && game.nameSize == 14 && game.nameGap == 4.f);
    // The HUD, the chat and the tilt of the ships: what was written in their C++, now in the file.
    CHECK(game.hud.gameOverText == "GAME OVER" && game.hud.pausedText == "PAUSED" && game.hud.bossText == "BOSS");
    CHECK(game.hud.scoreDigits == 6 && game.hud.bossBarW == 560.f && game.hud.shipScale == 1.5f);
    CHECK(game.chat.maxRows == 12 && game.chat.inputY == 655.f && game.chat.textSize == 16);
    CHECK(game.tilt.fullTiltTime == 0.15f && game.tilt.holdTime == 0.05f);

    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "rtype_test_visuals";
    std::filesystem::create_directories(dir);
    const std::string path = (dir / "visuals.json").string();
    const std::string explosions = R"("explosions": {"small": {"sheet": "s", "frames": [[0, 0, 8, 8]]},
                                                     "big": {"sheet": "b", "frames": [[0, 0, 16, 16]]}})";

    // Only the explosions are required: the rest keeps its defaults.
    write(path, "{" + explosions + "}");
    const Visuals minimal = Visuals::load(path);
    CHECK(minimal.font == "Audiowide-Regular" && minimal.stars.empty() && minimal.explosionLayer == 2);
    CHECK(minimal.bigExplosion.sheet == "b" && minimal.bigExplosion.sound.empty());
    CHECK(minimal.hud.gameOverText == "GAME OVER" && minimal.chat.maxRows == 12 && minimal.tilt.moveThreshold == 0.5f);
    write(path, R"({"hud": {"game_over": {"text": "YOU LOST"}}, "chat": {"max_rows": 5}, )" + explosions + "}");
    const Visuals changed = Visuals::load(path);
    CHECK(changed.hud.gameOverText == "YOU LOST" && changed.hud.gameOverSize == 96 && changed.chat.maxRows == 5);

    // Wrong values: refused with the file and the field.
    write(path, "{}");
    CHECK(throws([&] { Visuals::load(path); }));
    write(path, R"({"colors": {"self": [255, 0]}, )" + explosions + "}");
    CHECK(throws([&] { Visuals::load(path); }));
    write(path, R"({"colors": {"self": [300, 0, 0]}, )" + explosions + "}");
    CHECK(throws([&] { Visuals::load(path); }));
    write(path, R"({"explosions": {"small": {"sheet": "s", "frames": [[0, 0, 0, 8]]}, "big": {"sheet": "b", "frames": [[0, 0, 1, 1]]}}})");
    CHECK(throws([&] { Visuals::load(path); }));
    write(path, R"({"starfield": {"layers": [{"count": 3, "size": 0, "speed": 1}]}, )" + explosions + "}");
    CHECK(throws([&] { Visuals::load(path); }));
    write(path, R"({"hud": {"boss_bar": {"w": 4, "border": 2}}, )" + explosions + "}");
    CHECK(throws([&] { Visuals::load(path); }));   // a bar no wider than its border
    write(path, R"({"chat": {"max_rows": 0}, )" + explosions + "}");
    CHECK(throws([&] { Visuals::load(path); }));
    write(path, R"({"ship_tilt": {"full_tilt_time": 0}, )" + explosions + "}");
    CHECK(throws([&] { Visuals::load(path); }));
    CHECK(throws([&] { Visuals::load((dir / "missing.json").string()); }));

    std::filesystem::remove_all(dir);
    return TEST_MAIN_END();
}
