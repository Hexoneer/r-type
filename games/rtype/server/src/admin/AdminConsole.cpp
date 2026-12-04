/*
** AdminConsole
** File description:
** AdminConsole
*/

#include "admin/AdminConsole.hpp"
#include "../Log.hpp"

#include <cstdio>
#include <iostream>
#include <sstream>
#include <thread>

namespace rtype::server {

    AdminConsole::AdminConsole(NetServer &server, RoomsSystem &rooms) : _server(server), _rooms(rooms) {}

    void AdminConsole::start()
    {
        std::thread([this]() { loop(); }).detach();
    }

    void AdminConsole::loop()
    {
        std::string line;

        LogLine() << "[admin] type 'help' for the commands";
        while (true) {
            if (!std::getline(std::cin, line)) {
                // Ctrl+D must not close the console, it is the only clean way to quit.
                // stdin keeps its end-of-file state until it is cleared, as well as std::cin.
                std::clearerr(stdin);
                std::cin.clear();
                // Without a terminal (pipe, /dev/null), every read fails right away.
                std::this_thread::sleep_for(EOF_RETRY_DELAY);
                continue;
            }
            if (!line.empty() && !execute(line))
                return;
        }
    }

    bool AdminConsole::execute(const std::string &line)
    {
        std::istringstream input(line);
        std::string command;

        if (!(input >> command))
            return true;

        if (command == "help") {
            printHelp();
        } else if (command == "stats") {
            std::string username;

            if (input >> username)
                _server.showStats(username);
            else
                _server.showStats();
        } else if (command == "rooms") {
            _server.printRooms();
        } else if (command == "players") {
            _server.printPlayers();
        } else if (command == "scores") {
            _server.printScores();
        } else if (command == "kick") {
            kick(input);
        } else if (command == "ban") {
            ban(input);
        } else if (command == "unban") {
            unban(input);
        } else if (command == "quit") {
            LogLine() << "[admin] shutting down";
            _rooms.stop();
            return false;
        } else if (command == "say") {
            say(input);
        } else {
            LogLine() << "[admin] unknown command '" << command << "', type 'help'";
        }
        return true;
    }

    void AdminConsole::kick(std::istream &input)
    {
        std::string username;

        if (!(input >> username)) {
            LogLine() << "[admin] usage: kick <username>";
            return;
        }
        _server.kick(username);
    }

    void AdminConsole::ban(std::istream &input)
    {
        std::string username;

        if (!(input >> username)) {
            LogLine() << "[admin] usage: ban <username>";
            return;
        }
        _server.ban(username);
    }

    void AdminConsole::unban(std::istream &input)
    {
        std::string username;

        if (!(input >> username)) {
            LogLine() << "[admin] usage: unban <username>";
            return;
        }
        _server.unban(username);
    }

    void AdminConsole::say(std::istream &input)
    {
        std::string text;

        std::getline(input >> std::ws, text);
        if (text.empty()) {
            LogLine() << "[admin] usage: say <message>";
            return;
        }
        _server.say(text);
    }

    void AdminConsole::printHelp() const
    {
        LogLine() << "[admin] commands:\n"
            << "  help                 show this list\n"
            << "  stats                show the network stats\n"
            << "  stats <username>     show the network stats of a connected player\n"
            << "  rooms                list the open rooms\n"
            << "  players              list the players: room, seat, IP:port\n"
            << "  scores               show the 10 best scores\n"
            << "  kick <username>      remove a player from its room\n"
            << "  ban <username>       remove a player and refuse its account for good\n"
            << "  unban <username>     accept a banned account again\n"
            << "  say <message>        send a message to all players\n"
            << "  quit                 shut the server down";
    }
}
