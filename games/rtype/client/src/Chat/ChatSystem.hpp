/*
** ChatSystem
** File description:
** ChatSystem
*/

#ifndef CHATSYSTEM_HPP_
#define CHATSYSTEM_HPP_

#include "Chat.hpp"
#include "InputSystem.hpp"
#include "system/ISystem.hpp"
#include "../Console/ConsoleSystem.hpp"
#include "../Menu/Menu.hpp"
#include "../network/ChatLog.hpp"
#include "../network/NetClient.hpp"

/**
 * @brief Keys of the chat in game.
 *
 * Enter or T opens the chat, Enter sends the line, Escape closes it,
 * the arrows, the mouse wheel and Page up / Page down scroll the rows.
 * A line starting with '/' is a command of the console, run here and never sent:
 * its answer is shown in the chat box of this client only.
 * Added after the MenuSystem: while typing, the menu ignores the keys
 * (Escape does not open the pause) and the ship does not move.
 */
class ChatSystem : public ISystem {
    public:
        /// @brief Builds the system.
        /// @param chat The chat box.
        /// @param log Lines received.
        /// @param net Sends the lines.
        /// @param console Runs the lines starting with '/'.
        /// @param menu Tells whether the player is in game.
        /// @param input Keys and typed text.
        ChatSystem(Chat &chat, rtype::client::ChatLog &log, rtype::client::NetClient &net,
                   rtype::client::ConsoleSystem &console, const Menu &menu, const InputSystem &input);
        ~ChatSystem() override = default;

        /// @brief Runs the system for one tick.
        /// @param registry ECS world of the client.
        /// @param dt Duration of the tick.
        void update(Registry &registry, Clock::Duration dt) override;

    private:
        void handleKeys(Registry &registry);
        void submit(Registry &registry, const std::string &line);

        Chat &_chat;
        rtype::client::ChatLog &_log;
        rtype::client::NetClient &_net;
        rtype::client::ConsoleSystem &_console;
        const Menu &_menu;
        const InputSystem &_input;
        bool _inGame = false;
        bool _wasPlaying = false;   // last tick: the Enter of RESUME must not open the chat
};

#endif /* !CHATSYSTEM_HPP_ */
