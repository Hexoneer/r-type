/*
** R-Type
** File description:
** HitboxOverlay
*/

#ifndef HITBOXOVERLAY_HPP_
#define HITBOXOVERLAY_HPP_

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>
#include <nlohmann/json.hpp>
#include "ecs/IComponents.hpp"
#include "ProfilerOverlay.hpp"
#include "Registry.hpp"
#include "system/ISystem.hpp"

/// @brief The hitbox the server gives an entity (entities.json "Rigidbody2D"), kept on the entity the client
/// draws: its sprite is at the hitbox + (offsetX, offsetY).
class NetHitbox : public IComponents {
    public:
        /// @brief Builds the hitbox.
        /// @param w Width.
        /// @param h Height.
        /// @param offsetX Horizontal offset of the sprite from the hitbox.
        /// @param offsetY Vertical offset of the sprite from the hitbox.
        /// @param layer Collision layer (gives the color).
        /// @param name Entity name in entities.json.
        /// @param parts "hitboxes" of an odd shape, from the top-left.
        NetHitbox(float w, float h, float offsetX, float offsetY, std::string layer, std::string name,
                  std::vector<std::array<float, 4>> parts = {})
            : w(w), h(h), offsetX(offsetX), offsetY(offsetY), layer(std::move(layer)), name(std::move(name)), parts(std::move(parts)) {}
        ~NetHitbox() override = default;

        float w;            ///< Width.
        float h;            ///< Height.
        float offsetX;      ///< Horizontal offset of the sprite from the hitbox.
        float offsetY;      ///< Vertical offset of the sprite from the hitbox.
        std::string layer;  ///< Collision layer (gives the color).
        std::string name;   ///< Entity name in entities.json.
        std::vector<std::array<float, 4>> parts;   ///< "hitboxes" of an odd shape (a boss), from the top-left; none: the box.
};

namespace rtype::client {
    class GameScenes;
}

/**
 * @brief F3, shown with the profiler: the debug view of what the server checks.
 *
 * The outline of every hitbox (of each of its "hitboxes" for an odd shape, its outer box dimmed),
 * in the color of its layer (player green, monster red, shot yellow, enemy shot orange), and the
 * walls of the map of the level in magenta, placed with the map. Runs in Phase::Render, before the RenderSystem.
 */
class HitboxOverlay : public ISystem {
    public:
        /// @brief Builds the overlay.
        /// @param profiler Shown together with it.
        /// @param scenes Gives the scene of the level (its walls).
        /// @param screenWidth Width of the game: only the walls on the screen are drawn.
        HitboxOverlay(const ProfilerOverlay &profiler, const rtype::client::GameScenes &scenes, float screenWidth)
            : _profiler(profiler), _scenes(scenes), _screenWidth(screenWidth) {}

        /// @brief Runs the system for one tick.
        /// @param registry ECS world of the client.
        /// @param dt Duration of the tick.
        void update(Registry &registry, Clock::Duration dt) override;

    private:
        class Wall {
        public:
            float x, y, w, h;   // field pixels, the map at x = 0
        };

        // Reads the walls of the map of the level, when it changes.
        void loadWalls(const nlohmann::json *level);
        // The next rectangle of the pool, created if needed.
        void addRect(Registry &registry, float x, float y, float w, float h, const std::array<uint8_t, 4> &color);
        void addOutline(Registry &registry, float x, float y, float w, float h, const std::array<uint8_t, 4> &color);
        void clear(Registry &registry);

        const ProfilerOverlay &_profiler;
        const rtype::client::GameScenes &_scenes;
        float _screenWidth;
        std::string _stage;        // the "stage" of the level whose walls are loaded
        std::string _mapEntity;    // the entity of its map ("stage" of the scene)
        std::vector<Wall> _walls;
        std::vector<EntityHandle> _pool;
        std::size_t _used = 0;
};

#endif /* !HITBOXOVERLAY_HPP_ */
