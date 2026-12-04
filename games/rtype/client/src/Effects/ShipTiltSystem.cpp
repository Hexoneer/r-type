/*
** ShipTiltSystem
** File description:
** ShipTiltSystem
*/

#include "ShipTiltSystem.hpp"
#include "ShipTilt.hpp"
#include "Sprite.hpp"
#include "Transform2D.hpp"
#include <algorithm>

namespace {
    // Columns from the level one: 1 and 2 on its right go up, -1 and -2 on its left go down.
    int columnFor(float amount)
    {
        if (amount > 0.5f)
            return 2;
        if (amount > 0.1f)
            return 1;
        if (amount < -0.5f)
            return -2;
        if (amount < -0.1f)
            return -1;
        return 0;
    }
}

void ShipTiltSystem::update(Registry &registry, Clock::Duration dt)
{
    const float seconds = dt.count();

    registry.each<ShipTilt, Sprite, Transform2D>([&](EntityHandle, ShipTilt &tilt, Sprite &sprite, Transform2D &transform) {
        const float dy = transform.y - tilt.lastY;

        tilt.lastY = transform.y;
        if (dy < -_tilt.moveThreshold || dy > _tilt.moveThreshold) {
            tilt.direction = dy < 0.f ? 1 : -1;   // y vers le bas : dy < 0 = il monte
            tilt.stillTime = 0.f;
        } else {
            tilt.stillTime += seconds;
            if (tilt.stillTime > _tilt.holdTime)
                tilt.direction = 0;
        }
        const float target = static_cast<float>(tilt.direction);
        const float step = seconds / _tilt.fullTiltTime;

        tilt.amount = tilt.amount < target ? std::min(tilt.amount + step, target)
                                           : std::max(tilt.amount - step, target);
        sprite.srcX = tilt.levelX + tilt.columnWidth * static_cast<float>(columnFor(tilt.amount));
    });
}
