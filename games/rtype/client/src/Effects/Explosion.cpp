/*
** Explosion
** File description:
** Explosion
*/

#include "Explosion.hpp"
#include "Animation.hpp"
#include "Sprite.hpp"
#include "Transform2D.hpp"
#include <memory>

void spawnExplosion(Registry &registry, float centerX, float centerY, const rtype::client::ExplosionVisual &explosion, int layer)
{
    Animation anim(explosion.frames, explosion.frameTime, false);
    const AnimationFrame first = anim.frames.front();
    EntityHandle entity = registry.createEntity();

    anim.destroyOnEnd = true;
    registry.addComponent(entity, std::make_unique<Sprite>(explosion.sheet, first.x, first.y, first.w, first.h, layer));
    registry.addComponent(entity, std::make_unique<Animation>(std::move(anim)));
    registry.addComponent(entity, std::make_unique<Transform2D>(
        centerX - first.w * explosion.scale / 2.f, centerY - first.h * explosion.scale / 2.f,
        explosion.scale, explosion.scale));
}
