/*
** R-Type
** File description:
** UiSystem
*/

#include "UiSystem.hpp"

UiSystem::UiSystem(Ui &ui, const InputSystem &input, UiControls controls, PlaySound play)
    : _ui(ui), _input(input), _controls(controls), _play(std::move(play))
{
}

void UiSystem::update(Registry &registry, Clock::Duration dt)
{
    for (const std::string &sound : _ui.takeSounds())
        if (_play)
            _play(sound, _ui.theme().soundVolume);
    if (_ui.shown() && !(_blocked && _blocked())) {
        if (_input.isActionPressed(_controls.back)) {
            _ui.back();
        } else {
            const bool editing = _ui.editing();
            const bool down = editing ? _input.isKeyPressed(Keyboard::Down) || _input.isKeyPressed(Keyboard::Tab)
                                      : _input.isActionPressed(_controls.down);
            const bool up = editing ? _input.isKeyPressed(Keyboard::Up) : _input.isActionPressed(_controls.up);

            if (editing) {
                _ui.type(_input.typedText());
                if (_input.isKeyPressed(Keyboard::Backspace))
                    _ui.erase();
            } else {
                if (_input.isActionPressed(_controls.left))
                    _ui.adjust(-1);
                if (_input.isActionPressed(_controls.right))
                    _ui.adjust(1);
            }
            if (down)
                _ui.move(1);
            if (up)
                _ui.move(-1);
            if (_input.isActionPressed(_controls.select))
                _ui.confirm();
        }
    }
    _ui.update(registry, dt.count());
}
