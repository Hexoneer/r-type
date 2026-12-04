/*
** R-Type
** File description:
** Transform2D
*/

#pragma once

#include "ecs/IComponents.hpp"

/// @brief Position and scale of an entity on screen, used by the drawables.
class Transform2D : public IComponents {
public:
    /// @brief Builds a transform.
    /// @param x Horizontal position.
    /// @param y Vertical position.
    /// @param scaleX Horizontal scale.
    /// @param scaleY Vertical scale.
    Transform2D(float x = 0, float y = 0, float scaleX = 1.f, float scaleY = 1.f)
        : x(x), y(y), scaleX(scaleX), scaleY(scaleY) {}
    ~Transform2D() override = default;


    float x;      ///< Horizontal position (left edge, or middle of a centered Text).
    float y;      ///< Vertical position (top edge).
    float scaleX; ///< Horizontal scale.
    float scaleY; ///< Vertical scale.
};
