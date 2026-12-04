/*
** R-Type
** File description:
** CollisionEvents
*/

#pragma once

#include "ecs/Entity.hpp"

/**
 * @brief Result of a collision between two entities (missile hits monster,
 * player hit...).
 *
 * The pair is normalised: @c a has a lower layer number than @c b (or equal),
 * so a given pair of layers always reads the same way.
 */
class CollisionEvent {
public:
    EntityHandle a;      ///< First entity of the pair.
    EntityHandle b;      ///< Second entity of the pair.
    int layerA = 0;  ///< Layer of @c a.
    int layerB = 0;    ///< Layer of @c b.
};
