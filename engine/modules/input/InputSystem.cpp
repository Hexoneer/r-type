/*
** R-Type
** File description:
** InputSystem
*/

#include "InputSystem.hpp"

InputSystem::InputSystem(IInput& input)
    : _input(input)
{
}

InputSystem::State& InputSystem::state(ActionId action)
{
    if (action >= _actions.size())
        _actions.resize(static_cast<std::size_t>(action) + 1);
    return _actions[action];
}

const InputSystem::State* InputSystem::find(ActionId action) const
{
    return action < _actions.size() ? &_actions[action] : nullptr;
}

void InputSystem::bind(ActionId action, Keyboard key)
{
    state(action).keys.push_back(key);
}

void InputSystem::bind(ActionId action, PadButton button)
{
    state(action).buttons.push_back(button);
}

void InputSystem::unbind(ActionId action)
{
    if (action < _actions.size()) {
        _actions[action].keys.clear();
        _actions[action].buttons.clear();
    }
}

void InputSystem::setKeys(ActionId action, std::vector<Keyboard> keys)
{
    state(action).keys = std::move(keys);
}

const std::vector<Keyboard>& InputSystem::keys(ActionId action) const
{
    static const std::vector<Keyboard> none;
    const State* found = find(action);

    return found ? found->keys : none;
}

void InputSystem::update(Registry&, Clock::Duration)
{
    _input.update();
    _typed = _input.typedText();

    for (State& action : _actions) {
        bool down = false;
        bool pressed = false;

        for (Keyboard key : action.keys) {
            down = down || _input.isKeyDown(key);
            pressed = pressed || _input.isKeyPressed(key);
        }
        for (PadButton button : action.buttons) {
            down = down || _input.isButtonDown(button);
            pressed = pressed || _input.isButtonPressed(button);
        }
        // A key released while another bound key is still held does not end the action.
        action.pressed = (down || pressed) && !action.down;
        action.released = !down && action.down;
        action.down = down;
    }
}

bool InputSystem::isActionDown(ActionId action) const
{
    const State* found = find(action);

    return found && found->down;
}

bool InputSystem::isActionPressed(ActionId action) const
{
    const State* found = find(action);

    return found && found->pressed;
}

bool InputSystem::isActionReleased(ActionId action) const
{
    const State* found = find(action);

    return found && found->released;
}

bool InputSystem::isKeyPressed(Keyboard key) const
{
    return _input.isKeyPressed(key);
}

bool InputSystem::isKeyDown(Keyboard key) const
{
    return _input.isKeyDown(key);
}

std::optional<Keyboard> InputSystem::pressedKey() const
{
    for (std::size_t i = 1; i < static_cast<std::size_t>(Keyboard::Count); ++i) {
        if (_input.isKeyPressed(static_cast<Keyboard>(i)))
            return static_cast<Keyboard>(i);
    }
    return std::nullopt;
}

bool InputSystem::isGamepadConnected() const
{
    return _input.isGamepadConnected();
}

float InputSystem::wheelMove() const
{
    return _input.wheelMove();
}

const std::string& InputSystem::typedText() const
{
    return _typed;
}
