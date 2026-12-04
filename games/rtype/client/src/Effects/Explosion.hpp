/*
** Explosion
** File description:
** Explosion
*/

#ifndef EXPLOSION_HPP_
#define EXPLOSION_HPP_

#include "ecs/Registry.hpp"
#include "../Visuals/Visuals.hpp"

// Creates an explosion of visuals.json centered on (centerX, centerY); the entity destroys itself at the
// end of the animation (AnimationSystem).
void spawnExplosion(Registry &registry, float centerX, float centerY, const rtype::client::ExplosionVisual &explosion, int layer);

#endif /* !EXPLOSION_HPP_ */
