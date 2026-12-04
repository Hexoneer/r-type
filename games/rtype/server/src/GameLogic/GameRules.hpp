/*
** R-Type
** File description:
** GameRules
*/

#pragma once

#include <fstream>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <string>

/**
 * @brief Rules of the game that are not entities: game.json, next to entities.json.
 *
 *   "field":  size of the playing field, in pixels (the screen of the clients)
 *   "player": its entity, lives per game, seconds of invincibility after a hit, of respawn delay,
 *             of protection after a respawn, and where the ships start (seat n at y + n * spacing)
 *   "missile", "enemy_missile": entities of the shots; "default_monster": the one of /cheat spawn
 *
 * A missing field keeps its default (the values of R-Type).
 */
class GameRules {
public:
    float fieldWidth = 1280.f;              ///< "field.width": width of the playing field, in pixels.
    float fieldHeight = 720.f;              ///< "field.height": height of the playing field, in pixels.
    std::string playerEntity = "Player";    ///< "player.entity": entity of the ships in entities.json.
    int lives = 3;                          ///< "player.lives": lives per game.
    float invincibility = 1.5f;             ///< "player.invincibility": seconds of invincibility after a hit.
    float respawnDelay = 2.f;               ///< "player.respawn_delay": seconds before a dead player respawns.
    float spawnProtection = 2.f;            ///< "player.spawn_protection": seconds of protection after a respawn.
    float startX = 100.f;                   ///< "player.start.x": horizontal start of the ships.
    float startY = 100.f;                   ///< "player.start.y": vertical start of seat 0.
    float startSpacing = 100.f;             ///< "player.start.spacing": seat n starts at startY + n * startSpacing.
    std::string missile = "Missile";        ///< "missile": entity of the shots of the players.
    std::string enemyMissile = "EnemyMissile"; ///< "enemy_missile": entity of the shots of the monsters.
    std::string defaultMonster = "TrashMob"; ///< "default_monster": monster of /cheat spawn.

    /**
     * @brief Reads a game.json.
     *
     * @param path Path of the file.
     * @return The rules; a missing field keeps its default.
     * @throws std::runtime_error Naming the file, for an unreadable file or a wrong value.
     */
    static GameRules load(const std::string& path)
    {
        std::ifstream file(path);

        if (!file)
            throw std::runtime_error(path + ": cannot open the game rules");
        GameRules rules;

        try {
            const nlohmann::json root = nlohmann::json::parse(file);
            const nlohmann::json field = root.value("field", nlohmann::json::object());
            const nlohmann::json player = root.value("player", nlohmann::json::object());
            const nlohmann::json start = player.value("start", nlohmann::json::object());

            rules.fieldWidth = field.value("width", rules.fieldWidth);
            rules.fieldHeight = field.value("height", rules.fieldHeight);
            rules.playerEntity = player.value("entity", rules.playerEntity);
            rules.lives = player.value("lives", rules.lives);
            rules.invincibility = player.value("invincibility", rules.invincibility);
            rules.respawnDelay = player.value("respawn_delay", rules.respawnDelay);
            rules.spawnProtection = player.value("spawn_protection", rules.spawnProtection);
            rules.startX = start.value("x", rules.startX);
            rules.startY = start.value("y", rules.startY);
            rules.startSpacing = start.value("spacing", rules.startSpacing);
            rules.missile = root.value("missile", rules.missile);
            rules.enemyMissile = root.value("enemy_missile", rules.enemyMissile);
            rules.defaultMonster = root.value("default_monster", rules.defaultMonster);
        } catch (const std::exception& e) {
            throw std::runtime_error(path + ": " + e.what());
        }
        if (rules.fieldWidth <= 0.f || rules.fieldHeight <= 0.f || rules.lives <= 0 || rules.invincibility < 0.f
            || rules.respawnDelay < 0.f || rules.spawnProtection < 0.f)
            throw std::runtime_error(path + ": the field, the lives and the delays must be positive");
        return rules;
    }

    /**
     * @brief Path of a file in the folder of the entity file ("data/entities.json" -> "data/game.json").
     *
     * @param entitiesFile Path of entities.json.
     * @param name Name of the file, game.json by default.
     * @return Path of that file next to it.
     */
    static std::string pathNextTo(const std::string& entitiesFile, const std::string& name = "game.json")
    {
        const std::size_t slash = entitiesFile.find_last_of("/\\");

        return (slash == std::string::npos ? std::string() : entitiesFile.substr(0, slash + 1)) + name;
    }
};
