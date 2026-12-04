/*
** R-Type
** File description:
** IInput
*/

#pragma once

#include "Gamepad.hpp"
#include "Keyboard.hpp"
#include <string>

/**
 * @brief Abstract input device: the keyboard, and optionally a gamepad.
 *
 * The engine only knows this interface; a backend (e.g. RaylibInput) maps
 * its own key codes to the Keyboard enum. On the client, the actions
 * derived from these states are then sent to the server.
 */
class IInput {
public:
    virtual ~IInput() = default;

    /**
     * @brief Refreshes the device state; called once per tick.
     */
    virtual void update() = 0;

    /**
     * @brief Collects the events of the frame; called once per rendered frame.
     *
     * A frame can run no tick (more frames than ticks per second): a device
     * whose events only last one frame keeps them here until the next update().
     * Devices that do not need it keep this default.
     */
    virtual void poll() {}

    /**
     * @brief Tells whether a key is currently held down.
     *
     * @param key The key to test.
     * @return true while the key is held.
     */
    virtual bool isKeyDown(Keyboard key) const = 0;

    /**
     * @brief Tells whether a key went down during the current frame.
     *
     * @param key The key to test.
     * @return true only on the frame the key was pressed.
     */
    virtual bool isKeyPressed(Keyboard key) const = 0;

    /**
     * @brief Tells whether a key was released during the current frame.
     *
     * @param key The key to test.
     * @return true only on the frame the key was released.
     */
    virtual bool isKeyReleased(Keyboard key) const = 0;

    /**
     * @brief Gives the printable characters typed during the current frame.
     *
     * Follows the keyboard layout (unlike the Keyboard keys), for text fields.
     * Devices that cannot type text keep this default.
     *
     * @return The ASCII characters typed, in order; empty when nothing was typed.
     */
    virtual std::string typedText() const { return {}; }

    /**
     * @brief Gives how far the mouse wheel turned during the current frame.
     *
     * @return Positive away from the user (up), negative toward the user; 0 without a wheel.
     */
    virtual float wheelMove() const { return 0.f; }

    /**
     * @brief Tells whether a gamepad is plugged in.
     *
     * Devices without gamepad support keep this default, and every button reads as up.
     *
     * @return true while a gamepad can be read.
     */
    virtual bool isGamepadConnected() const { return false; }

    /**
     * @brief Tells whether a button of the first gamepad is currently held down.
     *
     * @param button The button to test.
     * @return true while the button is held.
     */
    virtual bool isButtonDown(PadButton button) const
    {
        (void)button;
        return false;
    }

    /**
     * @brief Tells whether a button of the first gamepad went down during the current frame.
     *
     * @param button The button to test.
     * @return true only on the frame the button was pressed.
     */
    virtual bool isButtonPressed(PadButton button) const
    {
        (void)button;
        return false;
    }

    /**
     * @brief Tells whether a button of the first gamepad was released during the current frame.
     *
     * @param button The button to test.
     * @return true only on the frame the button was released.
     */
    virtual bool isButtonReleased(PadButton button) const
    {
        (void)button;
        return false;
    }
};
