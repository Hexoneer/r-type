/*
** R-Type
** File description:
** Rect
*/

#include "Rect.hpp"
#include "IRenderer.hpp"

void Rect::draw(IRenderer& renderer, const Transform2D& transform) const
{
    renderer.drawRect(*this, transform);
}
