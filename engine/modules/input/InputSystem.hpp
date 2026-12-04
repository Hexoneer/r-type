/*
** R-Type
** File description:
** InputSystem
*/

#pragma once

#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "system/ISystem.hpp"
#include "Action.hpp"
#include "IInput.hpp"

/**
 * @brief ECS system that turns key and gamepad states into the actions of the game.
 *
 * The game declares its actions (an enum, see Action.hpp) and binds keys and gamepad
 * buttons to them with bind(); each tick, update() refreshes the device and recomputes
 * the action states, which the game then reads. An action is held while any of its keys
 * or buttons is held. Every method taking an ActionId also takes the enum of the game.
 */
class InputSystem : public ISystem {
public:
    /**
     * @brief Builds the system, with no action bound: the game binds its own.
     *
     * @param input Device to read; must outlive the system.
     */
    explicit InputSystem(IInput& input);
    ~InputSystem() override = default;

    /**
     * @brief Binds an additional key to an action.
     *
     * @param action The action triggered by the key.
     * @param key The key to bind.
     */
    void bind(ActionId action, Keyboard key);

    /**
     * @brief Binds an additional gamepad button to an action.
     *
     * @param action The action triggered by the button.
     * @param button The button to bind.
     */
    void bind(ActionId action, PadButton button);

    /**
     * @brief Removes every key and gamepad button bound to an action.
     *
     * @param action The action to clear.
     */
    void unbind(ActionId action);

    /**
     * @brief Replaces the keys of an action, its gamepad buttons kept.
     *
     * @param action The action to change.
     * @param keys Its new keys (none: only its buttons trigger it).
     */
    void setKeys(ActionId action, std::vector<Keyboard> keys);

    /**
     * @brief Gives the keys bound to an action.
     *
     * @param action The action.
     * @return Its keys, in the order they were bound.
     */
    const std::vector<Keyboard>& keys(ActionId action) const;

    /**
     * @brief Refreshes the device and the state of every action.
     *
     * @param registry Unused.
     * @param dt Unused.
     */
    void update(Registry& registry, Clock::Duration dt) override;

    /**
     * @brief Tells whether an action is held (one of its keys is down).
     *
     * @param action The action to test.
     * @return true while the action is held.
     */
    bool isActionDown(ActionId action) const;

    /**
     * @brief Tells whether an action started during the last update.
     *
     * @param action The action to test.
     * @return true only on the tick the action began.
     */
    bool isActionPressed(ActionId action) const;

    /**
     * @brief Tells whether an action ended during the last update.
     *
     * @param action The action to test.
     * @return true only on the tick the action ended.
     */
    bool isActionReleased(ActionId action) const;

    /**
     * @brief Tells whether a key went down during the last update, whatever its action.
     *
     * For screens that read the keys themselves, like a text field where
     * the letters bound to actions must not move the selection.
     *
     * @param key The key to test.
     * @return true only on the tick the key was pressed.
     */
    bool isKeyPressed(Keyboard key) const;

    /**
     * @brief Tells whether a key is held, whatever its action.
     *
     * @param key The key to test.
     * @return true while the key is down.
     */
    bool isKeyDown(Keyboard key) const;

    /**
     * @brief Gives a key that went down during the last update, for a screen that waits for one
     * (choosing the key of an action).
     *
     * @return The first key pressed in the order of the Keyboard enum, or nothing.
     */
    std::optional<Keyboard> pressedKey() const;

    /**
     * @brief Tells whether a gamepad is plugged in.
     *
     * @return true if a gamepad is connected.
     */
    bool isGamepadConnected() const;

    /**
     * @brief Gives the printable characters typed during the last update.
     *
     * @return The characters typed, in order; empty when nothing was typed.
     */
    const std::string &typedText() const;

    /**
     * @brief How far the mouse wheel turned since the last tick (positive: up).
     *
     * @return The wheel move, in notches.
     */
    float wheelMove() const;

    /// @brief bind() with an action of the game. @param action The action. @param key The key.
    template <ActionEnum E> void bind(E action, Keyboard key) { bind(actionId(action), key); }
    /// @brief bind() with an action of the game. @param action The action. @param button The button.
    template <ActionEnum E> void bind(E action, PadButton button) { bind(actionId(action), button); }
    /// @brief unbind() with an action of the game. @param action The action.
    template <ActionEnum E> void unbind(E action) { unbind(actionId(action)); }
    /// @brief setKeys() with an action of the game. @param action The action. @param keys Its new keys.
    template <ActionEnum E> void setKeys(E action, std::vector<Keyboard> keys) { setKeys(actionId(action), std::move(keys)); }
    /// @brief keys() with an action of the game. @param action The action. @return Its keys.
    template <ActionEnum E> const std::vector<Keyboard>& keys(E action) const { return keys(actionId(action)); }
    /// @brief isActionDown() with an action of the game. @param action The action. @return true while held.
    template <ActionEnum E> bool isActionDown(E action) const { return isActionDown(actionId(action)); }
    /// @brief isActionPressed() with an action of the game. @param action The action. @return true on the tick it began.
    template <ActionEnum E> bool isActionPressed(E action) const { return isActionPressed(actionId(action)); }
    /// @brief isActionReleased() with an action of the game. @param action The action. @return true on the tick it ended.
    template <ActionEnum E> bool isActionReleased(E action) const { return isActionReleased(actionId(action)); }

private:
    class State {
    public:
        std::vector<Keyboard> keys;
        std::vector<PadButton> buttons;
        bool down = false;
        bool pressed = false;
        bool released = false;
    };

    // The state of an action, created on its first binding.
    State& state(ActionId action);
    // nullptr for an action never bound.
    const State* find(ActionId action) const;

    IInput& _input;
    std::vector<State> _actions;   // indexed by ActionId
    std::string _typed;
};
