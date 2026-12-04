/*
** AdminConsole
** File description:
** AdminConsole
*/

#pragma once

#include "GameLogic/RoomsSystem.hpp"
#include "network/NetServer.hpp"

#include <chrono>
#include <istream>
#include <string>

namespace rtype::server {

    /**
     * @brief Reads admin commands on the standard input, in its own thread,
     * and forwards them to the server (stats, rooms, players, scores, kick, ban, unban, quit).
     */
    class AdminConsole {
        public:
            /// @brief Builds the console.
            /// @param server Server the commands act on (kick, ban...).
            /// @param rooms Rooms listed by the commands.
            AdminConsole(NetServer &server, RoomsSystem &rooms);

            /**
             * @brief Starts the thread, detached: it is almost always blocked in
             * getline, it could not be joined when the server shuts down.
             */
            void start();

        private:
            void loop();
            bool execute(const std::string &line);
            void kick(std::istream &input);
            void ban(std::istream &input);
            void unban(std::istream &input);
            void say(std::istream &input);
            void printHelp() const;

            static constexpr std::chrono::milliseconds EOF_RETRY_DELAY{100};

            NetServer &_server;
            RoomsSystem &_rooms;
    };
}
