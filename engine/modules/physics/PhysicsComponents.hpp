/*
** Engine
** File description:
** PhysicsComponents
*/

#pragma once

#include <string>
#include <vector>

class CollisionSystem;
class Parser;

/**
 * @brief The physics components in JSON, and the collision layers of an entity file: what a game needs to
 * write its entities without any C++ of its own.
 *
 * An entity file declares its layers by name, the pairs of them that collide, and gives each body a layer:
 *
 * @code
 * {
 *   "layers": ["player", "missile", "monster"],
 *   "collisions": [["missile", "monster"], ["player", "monster"]],
 *   "entities": [
 *     { "name": "TrashMob", "components": {
 *         "Rigidbody2D": { "w": 42, "h": 48, "layer": "monster" },
 *         "Velocity": { "speed": 200 } } }
 *   ]
 * }
 * @endcode
 *
 * The number of a layer is its position in "layers". A Rigidbody2D may list "hitboxes": [{ "x", "y", "w", "h" }],
 * boxes inside its w x h box that are the real shape (see Rigidbody2D::parts).
 */
namespace physics {

    /// @brief Registers the JSON components of this module for every Parser: "Rigidbody2D" and "Velocity". Idempotent.
    void registerComponents();

    /// @brief The names of the layers of the file loaded in @p parser, in order.
    /// @param parser A Parser that loaded an entity file.
    /// @return The "layers" section.
    /// @throws std::runtime_error If it is missing, not a list of names, or a name is declared twice.
    std::vector<std::string> layerNames(const Parser& parser);

    /// @brief The number of a layer of the file loaded in @p parser.
    /// @param parser A Parser that loaded an entity file.
    /// @param name Name of the layer.
    /// @return Its position in "layers".
    /// @throws std::runtime_error If the file has no such layer.
    int layerIndex(const Parser& parser, const std::string& name);

    /// @brief Makes the pairs of "collisions" of the file collide in @p collisions.
    /// @param collisions The system to set up.
    /// @param parser A Parser that loaded an entity file.
    /// @throws std::runtime_error If a pair is not two names of "layers".
    void allowCollisions(CollisionSystem& collisions, const Parser& parser);

    /// @brief Loads an entity file and checks it all, so that a game stops at start and not in the middle of a play.
    ///
    /// Registers the components, loads @p path, builds every template once (an unknown layer or a missing field
    /// names its entity) and checks "layers" and "collisions" when the file has them or a body needs them.
    /// @param parser The Parser that receives the templates.
    /// @param path The entity file.
    /// @throws std::runtime_error The file or the first problem found, with its name.
    void loadEntities(Parser& parser, const std::string& path);
}
