/*
** R-Type
** File description:
** RaylibInput
*/

#include "RaylibInput.hpp"
#include <raylib.h>

namespace {

// Keys Raylib does not know (F13-F24, media, browser...) map to KEY_NULL.
int toRaylib(Keyboard key)
{
    switch (key) {
    case Keyboard::A: return KEY_A;
    case Keyboard::B: return KEY_B;
    case Keyboard::C: return KEY_C;
    case Keyboard::D: return KEY_D;
    case Keyboard::E: return KEY_E;
    case Keyboard::F: return KEY_F;
    case Keyboard::G: return KEY_G;
    case Keyboard::H: return KEY_H;
    case Keyboard::I: return KEY_I;
    case Keyboard::J: return KEY_J;
    case Keyboard::K: return KEY_K;
    case Keyboard::L: return KEY_L;
    case Keyboard::M: return KEY_M;
    case Keyboard::N: return KEY_N;
    case Keyboard::O: return KEY_O;
    case Keyboard::P: return KEY_P;
    case Keyboard::Q: return KEY_Q;
    case Keyboard::R: return KEY_R;
    case Keyboard::S: return KEY_S;
    case Keyboard::T: return KEY_T;
    case Keyboard::U: return KEY_U;
    case Keyboard::V: return KEY_V;
    case Keyboard::W: return KEY_W;
    case Keyboard::X: return KEY_X;
    case Keyboard::Y: return KEY_Y;
    case Keyboard::Z: return KEY_Z;

    case Keyboard::Num0: return KEY_ZERO;
    case Keyboard::Num1: return KEY_ONE;
    case Keyboard::Num2: return KEY_TWO;
    case Keyboard::Num3: return KEY_THREE;
    case Keyboard::Num4: return KEY_FOUR;
    case Keyboard::Num5: return KEY_FIVE;
    case Keyboard::Num6: return KEY_SIX;
    case Keyboard::Num7: return KEY_SEVEN;
    case Keyboard::Num8: return KEY_EIGHT;
    case Keyboard::Num9: return KEY_NINE;

    case Keyboard::F1: return KEY_F1;
    case Keyboard::F2: return KEY_F2;
    case Keyboard::F3: return KEY_F3;
    case Keyboard::F4: return KEY_F4;
    case Keyboard::F5: return KEY_F5;
    case Keyboard::F6: return KEY_F6;
    case Keyboard::F7: return KEY_F7;
    case Keyboard::F8: return KEY_F8;
    case Keyboard::F9: return KEY_F9;
    case Keyboard::F10: return KEY_F10;
    case Keyboard::F11: return KEY_F11;
    case Keyboard::F12: return KEY_F12;

    case Keyboard::Numpad0: return KEY_KP_0;
    case Keyboard::Numpad1: return KEY_KP_1;
    case Keyboard::Numpad2: return KEY_KP_2;
    case Keyboard::Numpad3: return KEY_KP_3;
    case Keyboard::Numpad4: return KEY_KP_4;
    case Keyboard::Numpad5: return KEY_KP_5;
    case Keyboard::Numpad6: return KEY_KP_6;
    case Keyboard::Numpad7: return KEY_KP_7;
    case Keyboard::Numpad8: return KEY_KP_8;
    case Keyboard::Numpad9: return KEY_KP_9;
    case Keyboard::NumpadAdd: return KEY_KP_ADD;
    case Keyboard::NumpadSubtract: return KEY_KP_SUBTRACT;
    case Keyboard::NumpadMultiply: return KEY_KP_MULTIPLY;
    case Keyboard::NumpadDivide: return KEY_KP_DIVIDE;
    case Keyboard::NumpadDecimal: return KEY_KP_DECIMAL;
    case Keyboard::NumpadEnter: return KEY_KP_ENTER;
    case Keyboard::NumpadEqual: return KEY_KP_EQUAL;
    case Keyboard::NumLock: return KEY_NUM_LOCK;

    case Keyboard::Up: return KEY_UP;
    case Keyboard::Down: return KEY_DOWN;
    case Keyboard::Left: return KEY_LEFT;
    case Keyboard::Right: return KEY_RIGHT;

    case Keyboard::Insert: return KEY_INSERT;
    case Keyboard::Delete: return KEY_DELETE;
    case Keyboard::Home: return KEY_HOME;
    case Keyboard::End: return KEY_END;
    case Keyboard::PageUp: return KEY_PAGE_UP;
    case Keyboard::PageDown: return KEY_PAGE_DOWN;
    case Keyboard::Backspace: return KEY_BACKSPACE;
    case Keyboard::Enter: return KEY_ENTER;
    case Keyboard::Tab: return KEY_TAB;
    case Keyboard::Space: return KEY_SPACE;
    case Keyboard::Escape: return KEY_ESCAPE;

    case Keyboard::LShift: return KEY_LEFT_SHIFT;
    case Keyboard::RShift: return KEY_RIGHT_SHIFT;
    case Keyboard::LControl: return KEY_LEFT_CONTROL;
    case Keyboard::RControl: return KEY_RIGHT_CONTROL;
    case Keyboard::LAlt: return KEY_LEFT_ALT;
    case Keyboard::RAlt: return KEY_RIGHT_ALT;
    case Keyboard::LSuper: return KEY_LEFT_SUPER;
    case Keyboard::RSuper: return KEY_RIGHT_SUPER;
    case Keyboard::Menu: return KEY_MENU;
    case Keyboard::CapsLock: return KEY_CAPS_LOCK;
    case Keyboard::ScrollLock: return KEY_SCROLL_LOCK;

    case Keyboard::PrintScreen: return KEY_PRINT_SCREEN;
    case Keyboard::Pause: return KEY_PAUSE;

    case Keyboard::Grave: return KEY_GRAVE;
    case Keyboard::Minus: return KEY_MINUS;
    case Keyboard::Equal: return KEY_EQUAL;
    case Keyboard::LBracket: return KEY_LEFT_BRACKET;
    case Keyboard::RBracket: return KEY_RIGHT_BRACKET;
    case Keyboard::Backslash: return KEY_BACKSLASH;
    case Keyboard::Semicolon: return KEY_SEMICOLON;
    case Keyboard::Apostrophe: return KEY_APOSTROPHE;
    case Keyboard::Comma: return KEY_COMMA;
    case Keyboard::Period: return KEY_PERIOD;
    case Keyboard::Slash: return KEY_SLASH;

    default: return KEY_NULL;
    }
}

// Raylib knows up to 4 gamepads; the stick and the triggers count as held past half of their course.
constexpr int MAX_GAMEPADS = 4;
constexpr float AXIS_THRESHOLD = 0.5f;

int toRaylib(PadButton button)
{
    switch (button) {
    case PadButton::DpadUp: return GAMEPAD_BUTTON_LEFT_FACE_UP;
    case PadButton::DpadDown: return GAMEPAD_BUTTON_LEFT_FACE_DOWN;
    case PadButton::DpadLeft: return GAMEPAD_BUTTON_LEFT_FACE_LEFT;
    case PadButton::DpadRight: return GAMEPAD_BUTTON_LEFT_FACE_RIGHT;
    case PadButton::South: return GAMEPAD_BUTTON_RIGHT_FACE_DOWN;
    case PadButton::East: return GAMEPAD_BUTTON_RIGHT_FACE_RIGHT;
    case PadButton::West: return GAMEPAD_BUTTON_RIGHT_FACE_LEFT;
    case PadButton::North: return GAMEPAD_BUTTON_RIGHT_FACE_UP;
    case PadButton::LeftShoulder: return GAMEPAD_BUTTON_LEFT_TRIGGER_1;
    case PadButton::RightShoulder: return GAMEPAD_BUTTON_RIGHT_TRIGGER_1;
    case PadButton::LeftTrigger: return GAMEPAD_BUTTON_LEFT_TRIGGER_2;
    case PadButton::RightTrigger: return GAMEPAD_BUTTON_RIGHT_TRIGGER_2;
    case PadButton::Back: return GAMEPAD_BUTTON_MIDDLE_LEFT;
    case PadButton::Start: return GAMEPAD_BUTTON_MIDDLE_RIGHT;
    case PadButton::LeftThumb: return GAMEPAD_BUTTON_LEFT_THUMB;
    case PadButton::RightThumb: return GAMEPAD_BUTTON_RIGHT_THUMB;
    default: return GAMEPAD_BUTTON_UNKNOWN;
    }
}

// Whether a button is held on the pad, the stick directions and the triggers from their axes too
// (some pads only report the triggers as an axis, from -1 released to 1 fully pressed).
bool gamepadDown(int pad, PadButton button)
{
    switch (button) {
    case PadButton::LeftStickUp: return GetGamepadAxisMovement(pad, GAMEPAD_AXIS_LEFT_Y) < -AXIS_THRESHOLD;
    case PadButton::LeftStickDown: return GetGamepadAxisMovement(pad, GAMEPAD_AXIS_LEFT_Y) > AXIS_THRESHOLD;
    case PadButton::LeftStickLeft: return GetGamepadAxisMovement(pad, GAMEPAD_AXIS_LEFT_X) < -AXIS_THRESHOLD;
    case PadButton::LeftStickRight: return GetGamepadAxisMovement(pad, GAMEPAD_AXIS_LEFT_X) > AXIS_THRESHOLD;
    case PadButton::LeftTrigger:
        return IsGamepadButtonDown(pad, GAMEPAD_BUTTON_LEFT_TRIGGER_2)
            || GetGamepadAxisMovement(pad, GAMEPAD_AXIS_LEFT_TRIGGER) > 0.f;
    case PadButton::RightTrigger:
        return IsGamepadButtonDown(pad, GAMEPAD_BUTTON_RIGHT_TRIGGER_2)
            || GetGamepadAxisMovement(pad, GAMEPAD_AXIS_RIGHT_TRIGGER) > 0.f;
    default: {
        const int b = toRaylib(button);

        return b != GAMEPAD_BUTTON_UNKNOWN && IsGamepadButtonDown(pad, b);
    }
    }
}

} // namespace

void RaylibInput::pollGamepad()
{
    _gamepad = -1;
    for (int pad = 0; pad < MAX_GAMEPADS && _gamepad < 0; ++pad) {
        if (IsGamepadAvailable(pad))
            _gamepad = pad;
    }
    for (std::size_t i = 1; i < ButtonCount; ++i) {
        const bool down = _gamepad >= 0 && gamepadDown(_gamepad, static_cast<PadButton>(i));

        if (down && !_buttonDown[i])
            _buttonPressedPending[i] = true;
        if (!down && _buttonDown[i])
            _buttonReleasedPending[i] = true;
        _buttonDown[i] = down;
    }
}

bool RaylibInput::isGamepadConnected() const
{
    return _gamepad >= 0;
}

bool RaylibInput::isButtonDown(PadButton button) const
{
    std::size_t i = static_cast<std::size_t>(button);
    return i < ButtonCount && _buttonDown[i];
}

bool RaylibInput::isButtonPressed(PadButton button) const
{
    std::size_t i = static_cast<std::size_t>(button);
    return i < ButtonCount && _buttonPressed[i];
}

bool RaylibInput::isButtonReleased(PadButton button) const
{
    std::size_t i = static_cast<std::size_t>(button);
    return i < ButtonCount && _buttonReleased[i];
}

/**
 * @brief Gathers the presses, releases and characters of the frame.
 *
 * A key held long enough repeats its press (like in a text editor); the
 * actions of InputSystem are not affected since they only start on a key
 * that was up.
 */
void RaylibInput::poll()
{
    for (std::size_t i = 0; i < KeyCount; ++i) {
        int k = toRaylib(static_cast<Keyboard>(i));

        if (k == KEY_NULL)
            continue;
        if (IsKeyPressed(k) || IsKeyPressedRepeat(k))
            _pressedPending[i] = true;
        if (IsKeyReleased(k))
            _releasedPending[i] = true;
    }
    pollGamepad();
    _wheelPending += GetMouseWheelMove();
    // Only printable ASCII is kept.
    for (int c = GetCharPressed(); c != 0; c = GetCharPressed()) {
        if (c >= ' ' && c <= '~')
            _typedPending.push_back(static_cast<char>(c));
    }
}

/**
 * @brief Exposes what poll() gathered since the last tick, once.
 */
void RaylibInput::update()
{
    _pressed = _pressedPending;
    _released = _releasedPending;
    _typed = std::move(_typedPending);
    _wheel = _wheelPending;
    _wheelPending = 0.f;
    _buttonPressed = _buttonPressedPending;
    _buttonReleased = _buttonReleasedPending;
    _pressedPending.fill(false);
    _releasedPending.fill(false);
    _buttonPressedPending.fill(false);
    _buttonReleasedPending.fill(false);
    _typedPending.clear();
}

std::string RaylibInput::typedText() const
{
    return _typed;
}

float RaylibInput::wheelMove() const
{
    return _wheel;
}

bool RaylibInput::isKeyDown(Keyboard key) const
{
    int k = toRaylib(key);
    return k != KEY_NULL && IsKeyDown(k);
}

bool RaylibInput::isKeyPressed(Keyboard key) const
{
    std::size_t i = static_cast<std::size_t>(key);
    return i < KeyCount && _pressed[i];
}

bool RaylibInput::isKeyReleased(Keyboard key) const
{
    std::size_t i = static_cast<std::size_t>(key);
    return i < KeyCount && _released[i];
}
