/*
** R-Type
** File description:
** RaylibInput
*/

#pragma once

#include "IInput.hpp"
#include <array>
#include <cstddef>

/**
 * @brief Raylib implementation of IInput.
 *
 * Raylib polls events when the frame ends (RaylibRenderer::endFrame()), so a
 * window must be open for the states to change. Raylib keeps the presses,
 * releases and typed characters for one frame only: poll() must run on every
 * frame to keep them until the next update(), even on frames without a tick.
 *
 * The gamepad read is the first one plugged in (checked on every poll, so a pad
 * can be plugged during the game). The left stick and the triggers are read as
 * buttons, held past half of their course.
 */
class RaylibInput : public IInput {
public:
    RaylibInput() = default;
    ~RaylibInput() override = default;

    void update() override;
    void poll() override;
    bool isKeyDown(Keyboard key) const override;
    bool isKeyPressed(Keyboard key) const override;
    bool isKeyReleased(Keyboard key) const override;
    std::string typedText() const override;
    float wheelMove() const override;
    bool isGamepadConnected() const override;
    bool isButtonDown(PadButton button) const override;
    bool isButtonPressed(PadButton button) const override;
    bool isButtonReleased(PadButton button) const override;

private:
    static constexpr std::size_t KeyCount = static_cast<std::size_t>(Keyboard::Count);
    static constexpr std::size_t ButtonCount = static_cast<std::size_t>(PadButton::Count);

    // The buttons of the first gamepad, read on each poll(); the presses and releases found
    // by comparing two polls, kept until the next update() like the keys.
    void pollGamepad();

    // Gathered by poll() since the last update(), then exposed by update().
    std::array<bool, KeyCount> _pressedPending{};
    std::array<bool, KeyCount> _releasedPending{};
    std::string _typedPending;
    float _wheelPending = 0.f;
    std::array<bool, KeyCount> _pressed{};
    std::array<bool, KeyCount> _released{};
    std::string _typed;
    float _wheel = 0.f;
    int _gamepad = -1;   // raylib index of the pad read, -1: none
    std::array<bool, ButtonCount> _buttonDown{};
    std::array<bool, ButtonCount> _buttonPressedPending{};
    std::array<bool, ButtonCount> _buttonReleasedPending{};
    std::array<bool, ButtonCount> _buttonPressed{};
    std::array<bool, ButtonCount> _buttonReleased{};
};
