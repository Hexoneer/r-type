/*
** R-Type
** File description:
** UiSystem
*/

#pragma once

#include "InputSystem.hpp"
#include "Ui.hpp"
#include "system/ISystem.hpp"
#include <functional>
#include <string>

/**
 * @brief The actions of the game that move on the screens of a Ui.
 */
class UiControls {
public:
    ActionId up = 0;       ///< Previous widget.
    ActionId down = 0;     ///< Next widget.
    ActionId left = 0;     ///< Lowers a slider, previous choice.
    ActionId right = 0;    ///< Raises a slider, next choice.
    ActionId select = 0;   ///< Validates the widget.
    ActionId back = 0;     ///< Sends the "back" of the screen.
};

/**
 * @brief Drives a Ui with the actions of the InputSystem, then draws it.
 *
 * Up / Down move (on a field: only the arrows and Tab, the letters are typed), Left / Right change a
 * slider or a choice, Select validates, Back sends the "back" of the screen. The sounds asked by the Ui
 * are played through the given function, at the next tick: after the game read the events (a volume
 * changed is heard as it is now).
 */
class UiSystem : public ISystem {
public:
    /// Plays a sound of the theme at a volume (0 to 1).
    using PlaySound = std::function<void(const std::string &name, float volume)>;

    /// @brief Builds the system.
    /// @param ui The Ui to drive and draw.
    /// @param input Source of the actions.
    /// @param controls The actions of the game that move on the screens.
    /// @param play Plays the sounds asked by the Ui (optional).
    UiSystem(Ui &ui, const InputSystem &input, UiControls controls, PlaySound play = {});
    ~UiSystem() override = default;

    /// @brief Sets a condition under which the keys are for something else (a chat line...):
    /// the Ui is still drawn but does not react.
    /// @param blocked Returns true while the Ui must ignore the keys.
    void setBlocked(std::function<bool()> blocked) { _blocked = std::move(blocked); }

    /// @brief Sends the actions of the tick to the Ui, plays its sounds and draws it.
    /// @param registry The ECS world.
    /// @param dt Duration of the tick.
    void update(Registry &registry, Clock::Duration dt) override;

private:
    Ui &_ui;
    const InputSystem &_input;
    UiControls _controls;
    PlaySound _play;
    std::function<bool()> _blocked;
};
