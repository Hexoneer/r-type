/*
** R-Type
** File description:
** AnimationSystem
*/

#include "AnimationSystem.hpp"
#include "Animation.hpp"
#include "Sprite.hpp"
#include <vector>

namespace {
    void advance(Animation& anim, float dt)
    {
        if (anim.finished || anim.frameTime <= 0)
            return;
        anim.elapsed += dt;
        while (anim.elapsed >= anim.frameTime) {
            anim.elapsed -= anim.frameTime;
            if (anim.current + 1 < anim.frames.size()) {
                ++anim.current;
            } else if (anim.loop) {
                anim.current = 0;
            } else {
                anim.finished = true;
                return;
            }
        }
    }
}

void AnimationSystem::update(Registry& registry, Clock::Duration dt)
{
    std::vector<EntityHandle> ended;

    registry.each<Animation, Sprite>([&](EntityHandle h, Animation& anim, Sprite& sprite) {
        if (anim.frames.empty())
            return;
        if (anim.current >= anim.frames.size())   // frames replaced by a shorter list
            anim.current = 0;
        advance(anim, dt.count());
        if (anim.finished && anim.destroyOnEnd) {
            ended.push_back(h);
            return;
        }
        const AnimationFrame& frame = anim.frames[anim.current];

        sprite.srcX = frame.x;
        sprite.srcY = frame.y;
        sprite.srcW = frame.w;
        sprite.srcH = frame.h;
    });
    // Destroyed after the loop: no entity is removed while the arrays are being walked.
    for (EntityHandle h : ended)
        registry.destroyEntity(h);
}
