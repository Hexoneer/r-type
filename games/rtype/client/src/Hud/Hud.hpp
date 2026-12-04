/*
** Hud
** File description:
** Hud
*/

#ifndef HUD_HPP_
#define HUD_HPP_

#include <cstdint>
#include <optional>
#include <vector>
#include "Registry.hpp"
#include "../../../shared/protocol/Messages.hpp"
#include "../Visuals/Visuals.hpp"
#include "../network/EntityLooks.hpp"

/**
 * @brief In-game bar at the top of the screen.
 *
 * One block per player (ship in its color, lives, score), ours highlighted, "GAME OVER" when
 * everyone is out and "PAUSED BY ..." while another player has the pause screen open, and the
 * life bar of the boss at the bottom of the screen while it fights.
 * Fed with the GameStatus messages of the server.
 */
class Hud {
    public:
        /// @brief Builds an empty HUD.
        Hud() = default;
        ~Hud() = default;

        /// @brief Sets the size of the game, the font and colors of visuals.json; the defaults until then.
        /// @param visuals Content of visuals.json.
        void setVisuals(const rtype::client::Visuals &visuals) { _visuals = visuals; }

        /// @brief Sets the sprite of the player ships (entities.json), one row per seat; none until then.
        /// @param ship Look of the ships, nullptr for none.
        void setShip(const rtype::client::EntityLook *ship)
        {
            _ship = ship ? std::optional<rtype::client::EntityLook>(*ship) : std::nullopt;
        }

        /// @brief Shows a GameStatus.
        /// @param registry ECS world of the client.
        /// @param status Last GameStatus of the server.
        /// @param self Our seat, highlighted.
        void setStatus(Registry &registry, const rtype::protocol::GameStatusMsg &status, std::optional<uint8_t> self);
        /// @brief Hides the HUD (out of the game).
        /// @param registry ECS world of the client.
        void clear(Registry &registry);

    private:
        void render(Registry &registry);
        void addPlayer(Registry &registry, const rtype::protocol::PlayerStatus &player, float x);
        EntityHandle addText(Registry &registry, const std::string &content, float x, float y, int size, bool centered = false);
        // Black rectangle over the whole game, under the texts of the HUD.
        void addDim(Registry &registry, uint8_t alpha);
        void addRect(Registry &registry, float x, float y, float w, float h, uint8_t r, uint8_t g, uint8_t b, uint8_t a);
        // Bottom of the screen: "BOSS" and a bar filled to its life (percent).
        void addBossBar(Registry &registry, uint8_t life);

        rtype::client::Visuals _visuals;
        std::optional<rtype::client::EntityLook> _ship;
        std::optional<rtype::protocol::GameStatusMsg> _status;
        std::optional<uint8_t> _self;
        std::vector<EntityHandle> _entities;
};

#endif /* !HUD_HPP_ */
