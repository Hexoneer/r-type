/*
** R-Type
** File description:
** Keyboard
*/

#pragma once

#include <cstdint>

enum class Keyboard : std::uint16_t {
    Unknown = 0,

    // Lettres
    A, B, C, D, E, F, G, H, I, J, K, L, M,
    N, O, P, Q, R, S, T, U, V, W, X, Y, Z,

    // Rangée de chiffres
    Num0, Num1, Num2, Num3, Num4, Num5, Num6, Num7, Num8, Num9,

    // Touches de fonction
    F1, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12,
    F13, F14, F15, F16, F17, F18, F19, F20, F21, F22, F23, F24,

    // Pavé numérique
    Numpad0, Numpad1, Numpad2, Numpad3, Numpad4,
    Numpad5, Numpad6, Numpad7, Numpad8, Numpad9,
    NumpadAdd, NumpadSubtract, NumpadMultiply, NumpadDivide,
    NumpadDecimal, NumpadEnter, NumpadEqual, NumLock,

    // Flèches
    Up, Down, Left, Right,

    // Navigation / édition
    Insert, Delete, Home, End, PageUp, PageDown,
    Backspace, Enter, Tab, Space, Escape,

    // Modificateurs
    LShift, RShift,
    LControl, RControl,
    LAlt, RAlt,
    LSuper, RSuper,
    Menu,
    CapsLock, ScrollLock,

    // Système
    PrintScreen, Pause,

    // Ponctuation / symboles
    Grave,          // ` ~
    Minus,          // - _
    Equal,          // = +
    LBracket,       // [ {
    RBracket,       // ] }
    Backslash,      // \ |
    Semicolon,      // ; :
    Apostrophe,     // ' "
    Comma,          // , <
    Period,         // . >
    Slash,          // / ?
    NonUsBackslash, // < > (claviers ISO)

    // Multimédia
    MediaPlayPause, MediaStop, MediaNext, MediaPrevious,
    VolumeUp, VolumeDown, VolumeMute,

    // Navigateur
    BrowserBack, BrowserForward, BrowserRefresh,
    BrowserStop, BrowserSearch, BrowserFavorites, BrowserHome,

    Count // Nombre total de touches (toujours en dernier)
};
