/*
** RoomsSystem
** File description:
** RoomsSystem
*/

#pragma once

#include "Room.hpp"
#include "../network/NetServer.hpp"

#include <atomic>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

/**
 * @brief Runs every room of the server on the same port.
 *
 * The NetServer decides which room a client joins; the RoomsSystem creates
 * the room on its first event, hands each event to its room and destroys the
 * room as soon as the NetServer closes it, so that the id can be reused.
 * The NetServer drops what the old room sends between the reopening of its
 * id and its destruction here, thanks to the generation of the room.
 * Each room runs on its own thread: the RoomsSystem only dispatches events.
 * Each room plays the level asked by the client that opened it: a scene of the
 * level list (LEVEL_LIST_FILE), all read and checked at the start.
 */
class RoomsSystem {
public:
    /// Level scenes the rooms can play, in the order of their number; relative to the launch folder like scripts/.
    static constexpr const char* LEVEL_LIST_FILE = "scenes/levels.json";

    /**
     * @brief Reads and checks the level scenes.
     *
     * @param server Server whose events are dispatched to the rooms.
     * @param port Port of the server, shown in the logs.
     * @throws std::runtime_error If a level scene is invalid or names a script that does not exist:
     * the server does not start, rather than failing when a room opens.
     */
    RoomsSystem(rtype::server::NetServer& server, uint16_t port);
    ~RoomsSystem() = default;

    RoomsSystem(const RoomsSystem&) = delete;
    RoomsSystem& operator=(const RoomsSystem&) = delete;

    /**
     * @brief Starts the server and dispatches the events to the rooms, until stop().
     */
    void run();

    /**
     * @brief Asks run() to return. Can be called from another thread.
     */
    void stop();

private:
    void dispatch();

    rtype::server::NetServer& _server;
    uint16_t _port;
    std::vector<Scene> _levels;
    rtype::rules::RuleSet _ruleSet;   // rules.json: what a new room can be opened with
    std::map<uint32_t, std::unique_ptr<Room>> _rooms;
    std::atomic<bool> _running{true};
};
