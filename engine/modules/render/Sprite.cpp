/*
** R-Type
** File description:
** Sprite
*/

#include "Sprite.hpp"
#include "IRenderer.hpp"

void Sprite::prepare(IRenderer& renderer)
{
    if (texture == 0 && !url.empty())
        texture = renderer.loadTexture(url);
}

void Sprite::draw(IRenderer& renderer, const Transform2D& transform) const
{
    renderer.drawSprite(*this, transform.x, transform.y, transform.scaleX, transform.scaleY);
}
