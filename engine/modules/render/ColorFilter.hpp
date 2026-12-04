/*
** R-Type
** File description:
** ColorFilter
*/

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

/**
 * @brief Color correction applied to everything the renderer draws, for color blind players.
 *
 * Each mode shifts the colors a kind of color blindness confuses (red / green for protanopia and
 * deuteranopia, blue / yellow for tritanopia) toward colors that stay distinct for it.
 */
enum class ColorFilter : std::uint8_t {
    None,
    Protanopia,
    Deuteranopia,
    Tritanopia,
    Count ///< Number of filters (always last).
};

namespace color_filter {
    inline constexpr std::array<const char*, static_cast<std::size_t>(ColorFilter::Count)> NAMES = {
        "off", "protanopia", "deuteranopia", "tritanopia",
    };

    /**
     * @brief Name of a filter, to store it ("off", "protanopia", "deuteranopia", "tritanopia").
     */
    inline std::string name(ColorFilter filter)
    {
        const auto index = static_cast<std::size_t>(filter);

        return index < NAMES.size() ? NAMES[index] : NAMES[0];
    }

    /**
     * @brief The filter of a name given by name(), or nothing for an unknown name.
     */
    inline std::optional<ColorFilter> fromName(const std::string& name)
    {
        for (std::size_t i = 0; i < NAMES.size(); ++i) {
            if (name == NAMES[i])
                return static_cast<ColorFilter>(i);
        }
        return std::nullopt;
    }
}
