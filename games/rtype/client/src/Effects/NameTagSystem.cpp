/*
** NameTagSystem
** File description:
** NameTagSystem
*/

#include "NameTagSystem.hpp"
#include "NameTag.hpp"
#include "Sprite.hpp"
#include "Text.hpp"
#include "Transform2D.hpp"

void NameTagSystem::update(Registry &registry, Clock::Duration)
{
    registry.each<NameTag, Text, Transform2D>([&](EntityHandle, NameTag &tag, Text &text, Transform2D &transform) {
        const auto *ship = registry.getComponent<Transform2D>(tag.target);
        const auto *sprite = registry.getComponent<Sprite>(tag.target);

        if (!ship || !sprite)
            return;
        transform.x = ship->x + sprite->srcW * ship->scaleX / 2.f;
        transform.y = ship->y - _gap - static_cast<float>(text.size);
    });
}
