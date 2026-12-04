/*
** ChatSystem
** File description:
** ChatSystem
*/

#include "ChatSystem.hpp"
#include "../Controls/Controls.hpp"
#include <cmath>

namespace {
    constexpr char COMMAND_PREFIX = '/';
    constexpr int PAGE_STEP = 4;    // rows per Page up / Page down
    constexpr int WHEEL_STEP = 2;   // rows per notch of the mouse wheel
}

ChatSystem::ChatSystem(Chat &chat, rtype::client::ChatLog &log, rtype::client::NetClient &net,
                       rtype::client::ConsoleSystem &console, const Menu &menu, const InputSystem &input)
    : _chat(chat), _log(log), _net(net), _console(console), _menu(menu), _input(input)
{
}

void ChatSystem::submit(Registry &registry, const std::string &line)
{
    if (line[0] != COMMAND_PREFIX) {
        // Refused when too fast for the server (cooldown): nothing shown, as for any lost line.
        _net.sendChat(line);
        return;
    }
    for (std::string &answer : _console.run(registry, line.substr(1)))
        _log.pushConsole(std::move(answer));
}

void ChatSystem::handleKeys(Registry &registry)
{
    // Playing: not paused, not in the options, still connected.
    const bool playing = _menu.screen() == Menu::Screen::Hidden
                      && _net.getState() == rtype::client::NetClient::State::Connected;
    // The MenuSystem runs first: on the Enter that picks RESUME, the pause is already closed.
    const bool wasPlaying = _wasPlaying;

    _wasPlaying = playing;
    if (!_chat.typing()) {
        // The keyboard only: the button that selects on a gamepad also shoots.
        if (playing && wasPlaying && (_input.isKeyPressed(Keyboard::Enter) || _input.isKeyPressed(Keyboard::T))) {
            _chat.setSelf(_net.getUsername());
            // The T of this frame is not typed: the line starts empty.
            _chat.open(registry);
        }
        return;
    }
    if (!playing || _input.isActionPressed(Action::Back)) {
        _chat.close(registry);
        return;
    }
    if (_input.isActionPressed(Action::Select)) {
        if (std::optional<std::string> line = _chat.takeLine(registry))
            submit(registry, *line);
        return;
    }
    // The arrows are free while typing: there is no cursor to move in the line.
    int rows = static_cast<int>(std::lround(_input.wheelMove() * WHEEL_STEP));

    if (_input.isKeyPressed(Keyboard::Up))
        rows += 1;
    if (_input.isKeyPressed(Keyboard::Down))
        rows -= 1;
    if (_input.isKeyPressed(Keyboard::PageUp))
        rows += PAGE_STEP;
    if (_input.isKeyPressed(Keyboard::PageDown))
        rows -= PAGE_STEP;
    if (rows != 0)
        _chat.scroll(registry, rows);
    _chat.type(registry, _input.typedText());
    if (_input.isKeyPressed(Keyboard::Backspace))
        _chat.erase(registry);
}

void ChatSystem::update(Registry &registry, Clock::Duration dt)
{
    // Back to the menus: the lines of the room are gone.
    if (!_menu.inGame()) {
        if (_inGame)
            _chat.clear(registry);
        _inGame = false;
        _wasPlaying = false;
        return;
    }
    _inGame = true;
    handleKeys(registry);
    _chat.update(registry, _log, dt.count());
}
