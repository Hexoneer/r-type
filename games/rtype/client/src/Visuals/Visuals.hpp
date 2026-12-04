/*
** R-Type
** File description:
** Visuals
*/

#pragma once

#include "Animation.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace rtype::client {

    using Color = std::array<uint8_t, 3>;   ///< Red, green and blue, 0 to 255.

    /// @brief An explosion: its frames in the sheet ([x, y, w, h]), played once, and its sound.
    class ExplosionVisual {
    public:
        std::string sheet;                    ///< Texture name of the sprite sheet.
        std::vector<AnimationFrame> frames;   ///< Frames, played once.
        float frameTime = 0.07f;              ///< Seconds per frame.
        float scale = 2.f;                    ///< Scale of the sprite.
        std::string sound;                    ///< Sound played with it.
        float volume = 0.8f;                  ///< Volume of the sound (0 to 1).
    };

    /// @brief A layer of stars: the far ones slower and darker.
    class StarLayerVisual {
    public:
        int count = 0;        ///< Number of stars.
        float size = 2.f;     ///< Size, in pixels.
        float speed = 0.f;    ///< Pixels per second.
        uint8_t shade = 255;  ///< Gray level.
    };

    /// @brief Layout and texts of the HUD (visuals.json "hud"): the block of each player at the top, the boss bar at the
    /// bottom, the GAME OVER and PAUSED screens over the game. Positions in game pixels.
    class HudVisual {
    public:
        float shipScale = 1.5f;      ///< Scale of the ship of each block.
        float barX = 24.f;           ///< Left of the first block.
        float barY = 16.f;           ///< Top of the blocks.
        float blockMargin = 10.f;    ///< The 4 blocks share the width of the screen, minus this each.
        float livesX = 62.f;         ///< The lives ("x3"), from the left of the block.
        float scoreX = 122.f;        ///< The score, from the left of the block.
        float textY = 1.f;           ///< The texts, from the top of the blocks.
        int textSize = 22;           ///< Size of the lives and of the score.
        int scoreDigits = 6;         ///< The score is padded with zeros to this many digits.
        uint8_t outAlpha = 70;       ///< Opacity of the ship of a player with no life left.
        std::string gameOverText = "GAME OVER";   ///< Shown when every player lost.
        int gameOverSize = 96;                    ///< Its size.
        float gameOverY = -70.f;                  ///< Its top, from the middle of the screen.
        uint8_t gameOverDim = 150;                ///< Opacity of the black over the game.
        std::string pausedText = "PAUSED";        ///< Shown while another player has the pause open.
        int pausedSize = 64;                      ///< Its size.
        float pausedY = -60.f;                    ///< Its top, from the middle of the screen.
        std::string pausedByText = "BY ";         ///< Before the names of the players who paused.
        int pausedBySize = 24;                    ///< Size of that line.
        float pausedByY = 25.f;                   ///< Its top, from the middle of the screen.
        uint8_t pausedDim = 110;                  ///< Opacity of the black over the game.
        std::string bossText = "BOSS";            ///< Left of the boss bar.
        int bossTextSize = 18;                    ///< Its size.
        float bossTextGap = 78.f;                 ///< From the left of the text to the bar.
        float bossBarW = 560.f;                   ///< Width of the boss bar, centered.
        float bossBarH = 14.f;                    ///< Its height.
        float bossBarBottom = 30.f;               ///< Its top, from the bottom of the screen.
        float bossBorder = 2.f;                   ///< Its frame.
    };

    /// @brief Layout of the chat box over the game (visuals.json "chat"), in game pixels.
    class ChatVisual {
    public:
        float x = 20.f;              ///< Left of the box.
        float w = 620.f;             ///< Width of the box.
        float padding = 10.f;        ///< Between the box and its texts.
        int textSize = 16;           ///< Size of the texts.
        float rowH = 22.f;           ///< Height of a row.
        std::size_t maxRows = 12;    ///< Rows shown at once (the older ones scroll).
        float inputY = 655.f;        ///< Top of the input line.
        float inputH = 30.f;         ///< Height of the input line.
        float showTime = 8.f;        ///< Seconds the rows stay after a new line or after closing the input.
        float fadeTime = 1.f;        ///< The last seconds of it, fading.
        uint8_t boxAlpha = 170;      ///< Opacity of the box of the rows.
        uint8_t inputAlpha = 220;    ///< Opacity of the input line.
    };

    /// @brief How the ships tilt as they move up and down (visuals.json "ship_tilt").
    class ShipTiltVisual {
    public:
        float moveThreshold = 0.5f;   ///< Pixels per frame below which the ship is still.
        float holdTime = 0.05f;       ///< Seconds the tilt is kept when the moves stop (a network update skipped).
        float fullTiltTime = 0.15f;   ///< Seconds from level to fully tilted.
    };

    /**
     * @brief What the client draws and plays around the entities, read from visuals.json: the size of the game, the font, the colors
     * of the HUD and of the name tags, the layout and texts of the HUD, the explosions, the volume of the shots, the tilt of the
     * ships and the stars.
     *
     * The look of each entity is in entities.json (EntityLooks).
     */
    class Visuals {
    public:
        int screenWidth = 1280;         ///< Width of the game, in pixels: the window opens at it, the renderer scales it.
        int screenHeight = 720;         ///< Height of the game, in pixels.
        std::string font = "Audiowide-Regular";   ///< Font of the HUD, the chat and the name tags.
        Color self{255, 220, 60};       ///< Our own score and name.
        Color other{200, 210, 230};     ///< The other players.
        Color gameOver{240, 80, 80};    ///< "GAME OVER".
        Color paused{235, 240, 255};    ///< "PAUSED BY ...".
        Color boss{240, 80, 80};        ///< Life bar of the boss.
        Color frame{35, 110, 190};      ///< Frames of the menus and of the boss bar.

        int explosionLayer = 2;         ///< Draw layer of the explosions, above the entities (1).
        ExplosionVisual smallExplosion; ///< Explosion of the small entities.
        ExplosionVisual bigExplosion;   ///< Explosion of the ships and big monsters.

        float ownShotVolume = 0.5f;     ///< Volume of our shots (played 4 times a second in continuous fire).
        float otherShotVolume = 0.2f;   ///< Volume of the shots of the teammates, in the background.

        int nameSize = 14;              ///< Size of the name tags.
        int nameLayer = 2;              ///< Draw layer of the name tags.
        uint8_t nameAlpha = 200;        ///< Opacity of the name tags.
        float nameGap = 4.f;            ///< Pixels between the bottom of a name tag and the top of its ship.

        HudVisual hud;                  ///< Layout and texts of the HUD.
        ShipTiltVisual tilt;            ///< How the ships tilt.
        ChatVisual chat;                ///< Layout of the chat box.

        int starLayer = -1;             ///< Draw layer of the stars, under the stage maps (0) and the entities (1).
        std::vector<StarLayerVisual> stars; ///< Star layers, far to near.

        /// @brief Reads visuals.json.
        /// @param path Path of the file.
        /// @return The visuals.
        /// @throws std::runtime_error Naming the file and the field for a wrong file.
        static Visuals load(const std::string &path);
    };
}
