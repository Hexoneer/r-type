/*
** R-Type
** File description:
** Controls
*/

#pragma once

#include "Action.hpp"
#include "InputSystem.hpp"
#include "UiSystem.hpp"

/**
 * @brief The actions of R-Type, independent of the physical keys bound to them.
 */
enum class Action : ActionId {
    MoveUp,
    MoveDown,
    MoveLeft,
    MoveRight,
    Shoot,
    Select,
    Back,         ///< Leaves the current screen (menus, pause).
    Fullscreen,   ///< Switches between windowed and fullscreen.
    Talk,         ///< Voice chat: the microphone is sent while held (push-to-talk).
    Count         ///< Number of actions (always last).
};

namespace rtype::client {

    /**
     * @brief Binds the default keys of R-Type: arrows + space, WASD, Enter to select, Escape to
     * go back, F11 for fullscreen, V to talk; on a gamepad, d-pad or left stick to move, South / West / right
     * trigger to shoot, South to select, East or Start to go back.
     *
     * @param input The InputSystem of the client.
     */
    void bindDefaultControls(InputSystem &input);

    /// @brief The actions of R-Type that move on the screens of the UI.
    /// @return Move up / down / left / right, Select and Back.
    UiControls uiControls();
}
