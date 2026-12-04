/*
** R-Type
** File description:
** Gamepad
*/

#pragma once

#include <cstdint>

/**
 * @brief Gamepad buttons, independent of the graphics library and of the pad brand.
 *
 * The face buttons are named by their position: South is A on an Xbox pad and Cross on a
 * PlayStation one. The left stick is read as four buttons, held past half of its course.
 */
enum class PadButton : std::uint8_t {
    Unknown = 0,
    DpadUp, DpadDown, DpadLeft, DpadRight,
    South, East, West, North,
    LeftShoulder, RightShoulder,
    LeftTrigger, RightTrigger,
    Back, Start,
    LeftThumb, RightThumb,
    LeftStickUp, LeftStickDown, LeftStickLeft, LeftStickRight,
    Count ///< Number of buttons (always last).
};
