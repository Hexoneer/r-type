/*
** R-Type
** File description:
** EntityLooks
*/

#pragma once

#include "../../../shared/protocol/Messages.hpp"
#include <cstddef>
#include <array>
#include <optional>
#include <string>
#include <vector>

namespace rtype::client {

    /**
     * @brief How the client shows an entity kind: the "sprite" of its entry in entities.json.
     *
     * @code
     *   "sprite": { "sheet": "r-typesheet5", "x": 264, "y": 0, "w": 33, "h": 36,
     *               "frames": 8, "frame_time": 0.08,   animation: frames side by side, step apart
     *               "step": 33,                         distance between two frames (w by default): w can
     *                                                   keep only the drawn part of a wider cell
     *               "row_step": 17, "rows": 5,          variant: y + row_step * (network id % rows)
     *               "scale": 2,                         the server hitbox is scale x the frame
     *               "explosion": "small",               "none", "small" (default) or "big"
     *               "fire_sound": "shoot",              played when it appears (a shot)
     *               "ship": true,                       a player ship: name tag, tilt (the columns left and right of x), HUD
     *               "layer": 1 }                        draw order: 0 for a stage background (under the
     *                                                   entities, over the stars at -1), 1 by default
     * @endcode
     *
     * The server sends the top left corner of the hitbox ("Rigidbody2D" of "components"): a sprite of
     * another size is drawn centered on it (offsetX, offsetY).
     */
    class EntityLook {
        public:
            /// @brief Explosion shown when the entity is destroyed.
            enum class Explosion {
                None,   ///< Nothing (shots).
                Small,  ///< Small explosion (default).
                Big     ///< Big explosion (ships, big monsters).
            };

            std::string name;   ///< Name of the entity in entities.json, for the messages.
            std::string sheet;  ///< Texture name of the sprite sheet.
            float x = 0.f;      ///< Left edge of the first frame.
            float y = 0.f;      ///< Top edge of the first frame.
            float w = 0.f;      ///< Width of a frame.
            float h = 0.f;      ///< Height of a frame.
            std::size_t frames = 1;   ///< Frames of the animation.
            float step = 0.f;         ///< Distance between two frames (w by default).
            float frameTime = 0.1f;   ///< Seconds per frame.
            float rowStep = 0.f;      ///< Variant: y + rowStep * (network id % rows).
            std::size_t rows = 1;     ///< Number of variants.
            float scale = 2.f;        ///< The server hitbox is scale x the frame.
            Explosion explosion = Explosion::Small; ///< Explosion shown when destroyed.
            std::string fireSound;    ///< Sound played when it appears (a shot); empty for none.
            bool ship = false;        ///< A player ship: name tag, tilt.
            bool flipX = false;   ///< The frames are drawn mirrored ("flip_x").
            bool flipY = false;   ///< The frames are drawn upside down ("flip_y").
            int layer = 1;        ///< Draw order (0 for a stage background).
            float offsetX = 0.f;   ///< Added to the position of the hitbox to draw the sprite.
            float offsetY = 0.f;   ///< Added to the position of the hitbox to draw the sprite.
            float bodyW = 0.f;     ///< Width of the hitbox of the server ("Rigidbody2D"), 0 without one.
            float bodyH = 0.f;     ///< Height of the hitbox of the server, 0 without one.
            std::string bodyLayer; ///< Collision layer of the hitbox (for the F3 debug view).
            std::vector<std::array<float, 4>> bodyParts;   ///< "hitboxes": x, y, w, h from the top-left of the body.
    };

    /// @brief The looks of every entity kind, read from the same entities.json as the server: the kind
    /// sent in an EntitySpawn is the position of the entity in the file.
    class EntityLooks {
        public:
            /// @brief Reads the "sprite" of every entity of the file.
            /// @param path Path of entities.json.
            /// @return The looks.
            /// @throws std::runtime_error Naming the file and the entity if a "sprite" is invalid.
            static EntityLooks load(const std::string &path);

            /// @brief Look of an entity kind.
            /// @param kind Kind received in an EntitySpawn.
            /// @return The look, nullptr for a kind out of the file or without "sprite": the entity is not shown.
            const EntityLook *find(protocol::EntityKind kind) const;
            /// @brief Tells whether an entity kind is a player ship.
            /// @param kind Kind received in an EntitySpawn.
            /// @return true for a ship.
            bool isShip(protocol::EntityKind kind) const;
            /// @brief Look of the player ships (the first entity with "ship": true), for the HUD.
            /// @return The look, nullptr if no entity is a ship.
            const EntityLook *ship() const;

        private:
            std::vector<std::optional<EntityLook>> _looks;   // index = kind
    };
}
