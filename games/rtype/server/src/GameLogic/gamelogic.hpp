/*
** R-Type
** File description:
** gamelogic
*/

#pragma once

#include "ecs/Registry.hpp"
#include "Parser.hpp"
#include "PhysicsComponents.hpp"
#include "protocol/Messages.hpp"
#include "GameRules.hpp"
#include "protocol/Messages.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <unordered_map>
#include <vector>

/**
 * @brief State of the game shared by the server systems.
 *
 * Knows which entity is each player's ship, the keys they hold, and
 * creates / destroys the networked entities (every one gets a NetId). The
 * spawns and destructions are queued for the NetSendSystem to announce. The
 * rules themselves live in the systems of GameSystems.hpp.
 */
class gamelogic {
public:
    /**
     * @brief Loads the entity templates of a file and checks them (components, layers, collisions).
     *
     * @param entitiesFile Path of entities.json.
     * @return The templates, in the order of the file (an entity's position is its kind on the network).
     * @throws std::runtime_error If the file or a template is wrong, or it has more than 256 entities.
     */
    static Parser loadEntities(const std::string& entitiesFile);

    /// @brief Reads entities.json, game.json and rules.json of the launch folder.
    gamelogic() : _entities(loadEntities("entities.json")), _rules(GameRules::load("game.json")) { loadRuleDefaults("rules.json"); }
    /**
     * @brief Reads the entity file and the game.json next to it.
     *
     * @param entitiesFile Path of entities.json.
     * @param sceneFile Scene file of the level played.
     */
    explicit gamelogic(const std::string& entitiesFile, const std::string& sceneFile = "scenes/level1.json")
        : _entities(loadEntities(entitiesFile)), _rules(GameRules::load(GameRules::pathNextTo(entitiesFile))), _sceneFile(sceneFile)
    {
        loadRuleDefaults(GameRules::pathNextTo(entitiesFile, "rules.json"));
    }
    ~gamelogic() = default;

    /**
     * @brief Creates the ship of a player who just connected.
     *
     * @param registry ECS world of the room.
     * @param playerId Seat of the player.
     * @param username Account name, shown above the ship.
     */
    void addPlayer(Registry& registry, uint8_t playerId, const std::string& username = "");

    /**
     * @brief Destroys the ship of a player who left.
     *
     * @param registry ECS world of the room.
     * @param playerId Seat of the player.
     */
    void removePlayer(Registry& registry, uint8_t playerId);

    /**
     * @brief Stores the keys (protocol::InputKey bits) held by a player.
     *
     * @param playerId Seat of the player.
     * @param keys InputKey bits of its last PlayerInput.
     */
    void setInput(uint8_t playerId, uint8_t keys);

    /**
     * @brief Keys (protocol::InputKey bits) held by a player.
     *
     * @param playerId Seat of the player.
     * @return The InputKey bits.
     */
    uint8_t keys(uint8_t playerId) const;

    /**
     * @brief Ship of a player, if connected and alive.
     *
     * @param playerId Seat of the player.
     * @return The ship, or nothing.
     */
    std::optional<EntityHandle> player(uint8_t playerId) const;

    /**
     * @brief Player owning a ship.
     *
     * @param ship An entity.
     * @return The player id, or nothing if @p ship is not a player's ship.
     */
    std::optional<uint8_t> playerOf(EntityHandle ship) const;

    /**
     * @brief Destroys the ship of a player who died and removes one of their
     * lives. The player stays connected and respawns if a life is left.
     *
     * @param registry ECS world of the room.
     * @param playerId Seat of the player.
     */
    void killPlayer(Registry& registry, uint8_t playerId);

    /**
     * @brief Gives a new ship to a dead player, protected for a short time.
     *
     * @param registry ECS world of the room.
     * @param playerId Seat of the player.
     */
    void respawnPlayer(Registry& registry, uint8_t playerId);

    /**
     * @brief Tells whether a player is connected (alive or dead).
     *
     * @param playerId Seat of the player.
     * @return true if the seat is taken.
     */
    bool connected(uint8_t playerId) const;

    /**
     * @brief Lives left to a player (the current ship included).
     *
     * @param playerId Seat of the player.
     * @return The lives.
     */
    int lives(uint8_t playerId) const;

    /**
     * @brief Seconds left before a dead player respawns (modifiable).
     *
     * @param playerId Seat of the player.
     * @return Reference to the timer.
     */
    float& respawnTimer(uint8_t playerId);

    /**
     * @brief Tells whether every connected player lost all their lives.
     *
     * @return true if the game is over.
     */
    bool isGameOver() const;

    /**
     * @brief Destroys every entity but the players' ships (monsters, missiles).
     *
     * @param registry ECS world of the room.
     */
    void clearWorld(Registry& registry);

    /**
     * @brief Starts a new game: clears the world and gives every connected
     * player a new ship and all their lives back.
     *
     * @param registry ECS world of the room.
     */
    void restart(Registry& registry);

    /**
     * @brief Score of a player in the current game.
     *
     * @param playerId Seat of the player.
     * @return The score.
     */
    uint32_t score(uint8_t playerId) const;

    /**
     * @brief Gives points to a connected player.
     *
     * @param playerId Seat of the player.
     * @param points Points added.
     */
    void addScore(uint8_t playerId, uint32_t points);

    /**
     * @brief Lives and score of every connected player, and the game over,
     * as sent to the clients.
     *
     * @return The GameStatus message.
     */
    rtype::protocol::GameStatusMsg status() const;

    /**
     * @brief Sets the room this game runs in, shown by log().
     *
     * @param roomId Id of the room.
     */
    void setRoomId(uint32_t roomId) { _roomId = roomId; }
    /// @brief Sets the scene file of the level played.
    /// @param sceneFile Path of the scene file.
    void setSceneFile(const std::string& sceneFile) { _sceneFile = sceneFile; }

    /**
     * @brief Writes a line of the server log tagged with the room: "[room 3] wave 2".
     *
     * @param message The line.
     */
    void log(const std::string& message) const;

    /**
     * @brief Number of the current game, incremented by restart() and when
     * the last player leaves (lets the systems reset their own state).
     *
     * @return The number of the game.
     */
    uint32_t round() const;

    /**
     * @brief Seconds left before a player can shoot again (modifiable).
     *
     * @param playerId Seat of the player.
     * @return Reference to the cooldown.
     */
    float& cooldown(uint8_t playerId);

    /**
     * @brief Tells whether at least one player is connected.
     *
     * @return true if a seat is taken.
     */
    bool hasPlayers() const;

    /**
     * @brief Tells whether a connected player has the pause screen open (KEY_PAUSE):
     * the room does not run its rules until nobody has.
     *
     * @return true while the room is paused.
     */
    bool paused() const;

    /**
     * @brief Entity templates loaded from entities.json (the engine's Parser), with its layers and collisions.
     *
     * @return The templates.
     */
    const Parser& entities() const { return _entities; }

    /// @brief Number of a layer of entities.json ("monster"), the Body.layer of its entities.
    /// @param name Name of the layer.
    /// @return Its number.
    /// @throws std::runtime_error If the file has no such layer.
    int layer(const std::string& name) const { return physics::layerIndex(_entities, name); }

    /// @brief Hitbox size of an entity, to place it before creating it.
    /// @param name Entity name in entities.json.
    /// @return (width, height).
    /// @throws std::runtime_error If the entity does not exist or has no Rigidbody2D.
    std::pair<float, float> entitySize(const std::string& name) const;

    /// @brief Field, lives, delays and entities of the players and shots (game.json).
    /// @return The rules.
    const GameRules& rules() const { return _rules; }

    /**
     * @brief Sets the rules the room was opened with (rules.json: friendly fire, difficulty...), read by the scripts
     * with game.rule(). A rule not given keeps its default.
     *
     * @param values Rule name -> value.
     */
    void setRoomRules(const std::unordered_map<std::string, int>& values);
    /// @brief A rule of the room (rules.json), read by the scripts with game.rule(name).
    /// @param name Name of the rule.
    /// @return Its value, nullopt for a rule rules.json does not have.
    std::optional<int> rule(const std::string& name) const;
    /// @brief Lives of a ship at the start of a game: the rule "lives", else "player.lives" of game.json.
    /// @return The lives.
    int startLives() const;

    /// @brief Creates the default monster of game.json and announces it.
    /// @param registry ECS world of the room.
    /// @param x Horizontal position.
    /// @param y Vertical position.
    void spawnMob(Registry& registry, float x, float y);
    /// @brief Creates a monster of entities.json by name (Rigidbody2D layer "monster") and announces it.
    /// @param registry ECS world of the room.
    /// @param name Name in entities.json.
    /// @param x Horizontal position.
    /// @param y Vertical position.
    /// @return false for a name that is not a monster.
    bool spawnMonster(Registry& registry, const std::string& name, float x, float y);
    /// @brief Creates any entity of entities.json (a stage background...) and announces it.
    /// @param registry ECS world of the room.
    /// @param name Name in entities.json.
    /// @param x Horizontal position.
    /// @param y Vertical position.
    /// @return The entity.
    /// @throws std::runtime_error For an unknown name.
    EntityHandle spawnEntity(Registry& registry, const std::string& name, float x, float y);
    /// @brief Name in entities.json of an entity sent to the clients (its NetId).
    /// @param registry ECS world of the room.
    /// @param handle The entity.
    /// @return The name, nullopt if it has no NetId.
    std::optional<std::string> nameOf(Registry& registry, EntityHandle handle) const;
    /**
     * @brief Creates a missile fired by a player (who gets the points).
     *
     * @param registry ECS world of the room.
     * @param playerId Seat of the shooter.
     * @param x Horizontal position.
     * @param y Vertical position.
     */
    void spawnMissile(Registry& registry, uint8_t playerId, float x, float y);
    /**
     * @brief Creates any shot of entities.json fired by a player (who gets the points): the lasers.
     *
     * @param registry ECS world of the room.
     * @param playerId Seat of the shooter.
     * @param name Entity of the shot.
     * @param x Horizontal position.
     * @param y Vertical position.
     * @return The handle of the shot.
     * @throws std::runtime_error For an unknown name.
     */
    EntityHandle spawnShot(Registry& registry, uint8_t playerId, const std::string& name, float x, float y);
    /// @brief Creates an enemy missile and announces it.
    /// @param registry ECS world of the room.
    /// @param x Horizontal position.
    /// @param y Vertical position.
    /// @return The missile.
    EntityHandle spawnEnemyMissile(Registry& registry, float x, float y);

    /**
     * @brief Destroys a networked entity and queues its destruction message.
     *
     * Does nothing if the entity is already dead.
     *
     * @param registry ECS world of the room.
     * @param handle The entity.
     */
    void destroy(Registry& registry, EntityHandle handle);

    /**
     * @brief Spawn messages of every entity currently alive (for a new client).
     *
     * @param registry ECS world of the room.
     * @return One EntitySpawn per networked entity.
     */
    std::vector<rtype::protocol::EntitySpawnMsg> snapshot(Registry& registry) const;

    /**
     * @brief Position of every entity currently alive.
     *
     * @param registry ECS world of the room.
     * @return One EntityState per networked entity.
     */
    std::vector<rtype::protocol::EntityState> states(Registry& registry) const;

    /**
     * @brief Returns and forgets the entities created since the last call.
     *
     * @return Their spawn messages.
     */
    std::vector<rtype::protocol::EntitySpawnMsg> takeSpawned();

    /**
     * @brief Returns and forgets the network ids destroyed since the last call.
     *
     * @return The ids.
     */
    std::vector<uint32_t> takeDestroyed();

    /**
     * @brief Returns and forgets the (username, score) of the players whose
     * game ended since the last call: last life lost, left, or new game.
     *
     * A player may appear twice for the same game: only the best score of an
     * account is kept, so it does no harm.
     *
     * @return The (username, score) pairs.
     */
    std::vector<std::pair<std::string, uint32_t>> takeFinishedScores();

    /**
     * @brief Scene file of the level played in this room (waves, music), read by the scripts.
     *
     * @return Its path.
     */
    const std::string& sceneFile() const { return _sceneFile; }

    /// A cheat typed by an admin: (player, "<name> [args]"), run by scripts/cheats.py.
    using Cheat = std::pair<uint8_t, std::string>;

    /// @brief Queues a cheat received from an admin.
    /// @param playerId Seat of the admin.
    /// @param text The command, "<name> [args]".
    void queueCheat(uint8_t playerId, const std::string& text) { _cheats.emplace_back(playerId, text); }

    /// @brief Returns and forgets the cheats received since the last call.
    /// @return The cheats.
    std::vector<Cheat> takeCheats() { return std::exchange(_cheats, {}); }

    /// @brief Queues a chat line for one player (the answer to a cheat).
    /// @param playerId Seat of the player.
    /// @param text The line.
    void say(uint8_t playerId, const std::string& text) { _says.emplace_back(playerId, text); }

    /// @brief Returns and forgets the lines queued with say().
    /// @return The (player, line) pairs.
    std::vector<Cheat> takeSays() { return std::exchange(_says, {}); }

    /// @brief Sets the lives of a connected player (a dead one with lives left respawns by itself).
    /// @param playerId Seat of the player.
    /// @param lives New number of lives.
    void setLives(uint8_t playerId, int lives);

    /// Named numbers shared by the scripts of this room (the Python modules are shared by every room):
    /// the map reached its end, the boss is beaten... A new level clears them, except the ones of the
    /// players (named "player..."; their weapons), which only a new game clears.
    /// @param name Name of the value.
    /// @return The value, 0 for a name never set.
    float value(const std::string& name) const;
    /// @brief Sets a named number shared by the scripts of this room.
    /// @param name Name of the value.
    /// @param value New value.
    void setValue(const std::string& name, float value) { _values[name] = value; }

    /// The boss of the level is beaten: the Room goes on with the next level (or ends the game won).
    void levelDone() { _levelDone = true; }
    /// @brief Tells whether levelDone() was called since the last call.
    /// @return true once per levelDone().
    bool takeLevelDone() { return std::exchange(_levelDone, false); }
    /**
     * @brief Goes on with another level: the world cleared, the ships back at their start with the
     * same lives and scores, the values of the scripts forgotten, a new round.
     *
     * @param registry ECS world of the room.
     * @param sceneFile Scene file of the new level.
     */
    void nextLevel(Registry& registry, const std::string& sceneFile);

    /// @brief Sets the life of the boss, sent in the GameStatus (the bar of the clients).
    /// @param percent 1 to 100, 0 without a boss (clamped).
    void setBossLife(int percent) { _bossLife = static_cast<uint8_t>(std::clamp(percent, 0, 100)); }

private:
    // Everything the server knows about one player slot.
    class PlayerSlot {
    public:
        bool connected = false;
        std::optional<EntityHandle> ship;   // empty while dead
        uint8_t keys = 0;
        bool paused = false;   // KEY_PAUSE of the last input
        float cooldown = 0.f;
        int lives = 0;
        float respawn = 0.f;   // seconds before the respawn while dead
        uint32_t score = 0;
        std::string username;   // shown above its ship by the clients
    };

    Parser _entities;
    GameRules _rules;
    std::unordered_map<std::string, int> _roomRules;   // rules.json: defaults, then the ones of the room
    // The default of every rule of rules.json; nothing without the file.
    void loadRuleDefaults(const std::string& path);
    std::string _sceneFile = "scenes/level1.json";

    // Creates the entity @p name of entities.json at (x, y) and announces it to the clients.
    EntityHandle spawn(Registry& registry, const std::string& name, float x, float y, uint32_t netId);

    std::array<PlayerSlot, rtype::protocol::MAX_PLAYERS> _players;
    EntityHandle spawnShip(Registry& registry, uint8_t playerId);
    // Queues the score of a player whose game ended (players without an account are skipped).
    void finishGame(uint8_t playerId);

    uint32_t _nextNetId = rtype::protocol::MAX_PLAYERS;
    uint32_t _round = 0;
    uint32_t _roomId = 0;
    std::vector<rtype::protocol::EntitySpawnMsg> _spawned;
    std::vector<uint32_t> _destroyed;
    std::vector<std::pair<std::string, uint32_t>> _finishedScores;
    std::vector<Cheat> _cheats;
    std::vector<Cheat> _says;
    std::unordered_map<std::string, float> _values;
    uint8_t _bossLife = 0;
    bool _levelDone = false;
};
