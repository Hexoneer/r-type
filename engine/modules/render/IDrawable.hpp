/*
** R-Type
** File description:
** IDrawable
*/

#pragma once

#include "ecs/IComponents.hpp"
#include "Transform2D.hpp"

class IRenderer;

/**
 * @brief Component that the RenderSystem can draw (Sprite, Text, Rect...).
 *
 * Drawables are drawn by increasing layer, at the Transform2D of their entity.
 */
class IDrawable : public IComponents {
public:
    ~IDrawable() override = default;

    /// @brief Loads what the drawable needs before its first draw (a texture...).
    /// @param renderer Renderer that loads the resources.
    virtual void prepare(IRenderer& renderer) = 0;

    /// @brief Tells whether the drawable can be drawn.
    /// @return true once prepare() succeeded.
    virtual bool ready() const = 0;

    /// @brief Layer of the drawable: lower layers are drawn first (behind).
    /// @return The layer.
    virtual int drawLayer() const = 0;

    /// @brief Draws the drawable.
    /// @param renderer Renderer to draw with.
    /// @param transform Position and scale of the entity.
    virtual void draw(IRenderer& renderer, const Transform2D& transform) const = 0;
};
