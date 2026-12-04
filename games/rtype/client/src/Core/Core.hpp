/*
** Core
** File description:
** Core
*/

#ifndef CORE_HPP_
#define CORE_HPP_

#include "../Chat/Chat.hpp"
#include "../Hud/Hud.hpp"
#include "../Menu/Menu.hpp"
#include "../Menu/MenuSystem.hpp"
#include "Engine.hpp"
#include "AudioSystem.hpp"
#include "RaylibAudio.hpp"
#include "RaylibRenderer.hpp"
#include "RaylibInput.hpp"
#include "InputSystem.hpp"
#include "../network/ChatLog.hpp"
#include "../network/InterpolationClock.hpp"
#include "../network/EntityLooks.hpp"
#include "../Visuals/Visuals.hpp"
#include "../network/NetClient.hpp"
#include "../Scene/Scenes.hpp"
#include <memory>
#include <string>

/**
 * @brief The client program: builds the window, the engine and every system, then runs the main loop.
 */
class Core {
    public:
        /// @brief Builds the client.
        /// @param host Address of the server.
        /// @param port Port of the server.
        Core(const std::string &host, uint16_t port);
        ~Core() = default;

        /// @brief Runs the main loop until the window is closed or QUIT is picked.
        void run();

    private:
        std::string _host;
        uint16_t _port;
        rtype::client::NetClient _net;
        rtype::client::InterpolationClock _netClock;
        rtype::client::ChatLog _chat;
        // Size of the game, font, colors, explosions, sounds and stars around the entities (visuals.json):
        // before the window, which opens at that size.
        rtype::client::Visuals _visuals;

        RaylibRenderer _renderer;
        RaylibInput _input;
        RaylibAudio _audio;
        // Screens described in ui/*.json, filled by the menu.
        Ui _ui;
        Menu _menu;
        Hud _hud;
        Chat _chatBox;
        Engine _engine;
        // How each entity kind announced by the server is shown (entities.json).
        rtype::client::EntityLooks _looks;
        // Built once the AudioSystem exists: its scenes play their music through it.
        std::unique_ptr<rtype::client::GameScenes> _scenes;
};

#endif /* !CORE_HPP_ */
