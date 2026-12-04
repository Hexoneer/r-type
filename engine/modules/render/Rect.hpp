/*
** R-Type
** File description:
** Rect
*/

#pragma once

#include <cstdint>
#include "IDrawable.hpp"

/// @brief Plain colored rectangle, no texture: stars, particles, health bars...
class Rect : public IDrawable {
public:
    /// @brief Builds an empty rectangle (not drawn).
    Rect() = default;
    ~Rect() override = default;

    /// @brief Builds a white rectangle.
    /// @param width Width.
    /// @param height Height.
    /// @param layer Draw layer.
    Rect(float width, float height, int layer = 0)
        : width(width), height(height), layer(layer) {}
    /// @brief Nothing to load for a rectangle.
    void prepare(IRenderer&) override {}
    /// @brief Tells whether the rectangle has a size.
    /// @return true if width and height are positive.
    bool ready() const override { return width > 0 && height > 0; }
    /// @copydoc IDrawable::drawLayer
    int drawLayer() const override { return layer; }
    /// @copydoc IDrawable::draw
    void draw(IRenderer& renderer, const Transform2D& transform) const override;

    float width = 0;  ///< Width.
    float height = 0; ///< Height.
    int layer = 0;    ///< Draw layer.
    /// @{
    uint8_t r = 255, g = 255, b = 255, a = 255; ///< Color: red, green, blue and alpha, 0 to 255.
    /// @}
};
