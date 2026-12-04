/*
** R-Type
** File description:
** Controls
*/

#include "Controls.hpp"

namespace rtype::client {

    void bindDefaultControls(InputSystem &input)
    {
        input.bind(Action::MoveUp, Keyboard::Up);
        input.bind(Action::MoveUp, Keyboard::W);
        input.bind(Action::MoveDown, Keyboard::Down);
        input.bind(Action::MoveDown, Keyboard::S);
        input.bind(Action::MoveLeft, Keyboard::Left);
        input.bind(Action::MoveLeft, Keyboard::A);
        input.bind(Action::MoveRight, Keyboard::Right);
        input.bind(Action::MoveRight, Keyboard::D);
        input.bind(Action::Shoot, Keyboard::Space);
        input.bind(Action::Select, Keyboard::Enter);
        input.bind(Action::Back, Keyboard::Escape);
        input.bind(Action::Fullscreen, Keyboard::F11);
        input.bind(Action::Talk, Keyboard::V);

        input.bind(Action::MoveUp, PadButton::DpadUp);
        input.bind(Action::MoveUp, PadButton::LeftStickUp);
        input.bind(Action::MoveDown, PadButton::DpadDown);
        input.bind(Action::MoveDown, PadButton::LeftStickDown);
        input.bind(Action::MoveLeft, PadButton::DpadLeft);
        input.bind(Action::MoveLeft, PadButton::LeftStickLeft);
        input.bind(Action::MoveRight, PadButton::DpadRight);
        input.bind(Action::MoveRight, PadButton::LeftStickRight);
        input.bind(Action::Shoot, PadButton::South);
        input.bind(Action::Shoot, PadButton::West);
        input.bind(Action::Shoot, PadButton::RightTrigger);
        input.bind(Action::Select, PadButton::South);
        input.bind(Action::Back, PadButton::East);
        input.bind(Action::Back, PadButton::Start);
    }

    UiControls uiControls()
    {
        return UiControls{actionId(Action::MoveUp), actionId(Action::MoveDown), actionId(Action::MoveLeft),
            actionId(Action::MoveRight), actionId(Action::Select), actionId(Action::Back)};
    }
}
