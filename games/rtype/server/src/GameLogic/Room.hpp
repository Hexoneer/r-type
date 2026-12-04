/*
** Room
** File description:
** Room
*/

#pragma once

#include "Engine.hpp"
#include "system/Scene.hpp"
#include "gamelogic.hpp"
#include "../network/NetServer.hpp"

#include <atomic>
#include <cstdint>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

/**
 * @brief One game in progress: its own world, rules and players, run by its
 * own thread so that the rooms play in parallel.
 *
 * The RoomsSystem pushes the network events of the room in its inbox (from
 * the main thread); the room's NetReceiveSystem applies them on its next step
 * (from the room's thread).
 */
class Room {
public:
    /**
     * @brief Builds the systems of the room, with the scripts of its level scene, and starts its thread.
     *
     * Once the boss of a level is beaten, the room goes on with the next one of @p levels; after
     * the last one, the game is won and the players go back to the menus.
     *
     * @param server Server that sends the packets of the room.
     * @param id Id of the room.
     * @param generation Generation of the id, to drop the packets of an older room of the same id.
     * @param levels Level scenes, checked by the RoomsSystem (their scripts exist); must outlive the room.
     * @param level The one played first.
     * @param rules Rules the room was opened with (rules.json), read by the scripts with game.rule().
     */
    Room(rtype::server::NetServer& server, uint32_t id, uint32_t generation, const std::vector<Scene>& levels, uint8_t level,
         const std::unordered_map<std::string, int>& rules = {});

    /**
     * @brief Stops the thread of the room and waits for its last step.
     */
    ~Room();

    Room(const Room&) = delete;
    Room& operator=(const Room&) = delete;

    /**
     * @brief Queues a network event for the next step. Thread-safe.
     *
     * @param event Event received for this room.
     */
    void push(rtype::server::NetEvent event);

    /// @brief Id of the room.
    /// @return The id.
    uint32_t id() const { return _id; }
    /// @brief Generation of the id of the room.
    /// @return The generation.
    uint32_t generation() const { return _generation; }

private:
    /**
     * @brief Body of the thread: steps the engine until the room is destroyed.
     */
    void loop();

    /// The Script entities of a level scene, in its order: "logic" ones, then "physics" ones.
    void addScripts(const Scene& level);
    /// The next level, or the end of the game after the last one.
    void nextLevel();

    rtype::server::NetServer& _server;
    uint32_t _id;
    uint32_t _generation;   ///< Opening of the id given by the NetServer: tags what the room sends.
    const std::vector<Scene>& _levels;
    uint8_t _level;
    net::ThreadSafeQueue<rtype::server::NetEvent> _inbox;
    gamelogic _game;
    Engine _engine;
    std::atomic<bool> _running{true};
    // Declared last: the thread starts once every member above is built.
    std::thread _thread;
};
