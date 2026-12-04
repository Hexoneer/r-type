/*
** R-Type
** File description:
** Text
*/

#include "Text.hpp"
#include "IRenderer.hpp"

void Text::draw(IRenderer& renderer, const Transform2D& transform) const
{
    renderer.drawText(*this, transform);
}
