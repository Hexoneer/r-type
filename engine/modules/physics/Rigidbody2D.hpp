/*
** R-Type
** File description:
** Rigidbody2D
*/

#pragma once

#include "AABB.hpp"
#include "ecs/IComponents.hpp"
#include <vector>

/**
 * @brief ECS component giving an entity a collision box and a layer.
 *
 * The layer is a plain number chosen by the game (e.g. 0 = players,
 * 1 = missiles, 2 = monsters): the engine gives it no meaning. Which layers
 * collide together is decided in CollisionSystem::allow().
 *
 * The box is stored in world coordinates: the game keeps it in sync with
 * the entity position through setPosition() (the physics module does not
 * depend on the game components).
 *
 * `box` is the outer box of the entity (position, network, broad phase).
 * An entity of an odd shape (a boss) can also list `parts`: smaller boxes,
 * relative to the top-left corner of `box`, that are the real hitbox. With
 * no part, the whole `box` is the hitbox.
 */
class Rigidbody2D : public IComponents {
public:
    Rigidbody2D() = default;

    /**
     * @brief Builds a rigid body.
     *
     * @param box Collision box, in world coordinates.
     * @param layer Layer number of the entity.
     */
    Rigidbody2D(AABB box, int layer) : box(box), layer(layer) {}
    ~Rigidbody2D() override = default;


    /**
     * @brief Moves the box so that its top-left corner is at (x, y).
     *
     * @param x New left edge.
     * @param y New top edge.
     */
    void setPosition(float x, float y) { box.x = x; box.y = y; }

    /**
     * @brief Tests whether the hitboxes of two bodies overlap.
     *
     * The outer boxes are tested first; then every part of each body (or its
     * whole box when it has none) against the other one.
     *
     * @param o The other body.
     * @return true if one part of this body overlaps one part of @p o.
     */
    bool overlaps(const Rigidbody2D& o) const
    {
        if (!box.intersects(o.box))
            return false;
        if (parts.empty() && o.parts.empty())
            return true;
        const std::size_t n = parts.empty() ? 1 : parts.size();
        const std::size_t m = o.parts.empty() ? 1 : o.parts.size();

        for (std::size_t i = 0; i < n; ++i) {
            const AABB a = world(i);

            for (std::size_t j = 0; j < m; ++j)
                if (a.intersects(o.world(j)))
                    return true;
        }
        return false;
    }

    AABB box;                ///< Outer box, in world coordinates.
    std::vector<AABB> parts; ///< Hitbox parts relative to the top-left of `box`; empty = the whole box.
    int layer = 0;  ///< Layer number, meaning defined by the game.

private:
    /// Part @p i in world coordinates (the whole box when there is no part).
    AABB world(std::size_t i) const
    {
        if (parts.empty())
            return box;
        return {box.x + parts[i].x, box.y + parts[i].y, parts[i].w, parts[i].h};
    }
};
