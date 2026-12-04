/*
** R-Type
** File description:
** GameBindings
*/

#pragma once
#ifdef RTYPE_SCRIPTING

#include "ISystem.hpp"
#include "CollisionSystem.hpp"
#include "system/Scene.hpp"
#include "../GameLogic/gamelogic.hpp"
#include <string>
#include <vector>

/**
 * @brief Gives the Python module `game` access to the gamelogic of a room.
 *
 * Must be added to the scheduler before the ScriptSystem: each tick it
 * records, for the thread of the room, the game the scripts talk to.
 */
class GameBindingSystem : public ISystem {
public:
    explicit GameBindingSystem(gamelogic& game) : _game(game) {}
    ~GameBindingSystem() override = default;

    void update(Registry& registry, Clock::Duration dt) override;

    /**
     * @brief Collision system whose events and layers the scripts of the physics group read.
     */
    void setCollisions(CollisionSystem& collisions) { _collisions = &collisions; }

    /**
     * @brief Game of the room running on the calling thread.
     * @throws std::runtime_error if no GameBindingSystem ran on this thread.
     */
    static gamelogic& game();

    /**
     * @brief Collision system of the room running on the calling thread.
     * @throws std::runtime_error if none was given to the GameBindingSystem.
     */
    static CollisionSystem& collisions();

private:
    gamelogic& _game;
    CollisionSystem* _collisions = nullptr;
};

/**
 * @brief The Python systems of a scene: its "scripts" of the group @p group ("logic", "physics").
 *
 * In the order of the scene file, which is the order they run in; none if the scene has no such group.
 * Each one must be a module of @p dir (dir/<name>.py).
 * @throws std::runtime_error If the list is not a list of names, or a module is missing.
 */
std::vector<std::string> sceneScripts(const Scene& scene, const std::string& group, const std::string& dir);

#endif
