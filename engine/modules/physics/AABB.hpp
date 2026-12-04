/*
** R-Type
** File description:
** AABB
*/

#pragma once

/**
 * @brief Axis-aligned bounding box used for collision tests.
 *
 * Defined by its top-left corner (x, y) and its size; the y axis points
 * down like on screen. Boxes that only touch by an edge do not overlap.
 */
class AABB {
public:
    float x = 0.f;  ///< Left edge.
    float y = 0.f;  ///< Top edge.
    float w = 0.f;  ///< Width.
    float h = 0.f;  ///< Height.

    /**
     * @brief Tests whether this box overlaps another one.
     *
     * @param o The other box.
     * @return true if the interiors intersect (touching edges do not count).
     */
    bool intersects(const AABB& o) const {
        return x < o.x + o.w && o.x < x + w && y < o.y + o.h && o.y < y + h;
    }

    /**
     * @brief Tests whether a point lies inside the box.
     *
     * @param px X of the point.
     * @param py Y of the point.
     * @return true if the point is inside (left/top edges included, right/bottom excluded).
     */
    bool contains(float px, float py) const {
        return px >= x && px < x + w && py >= y && py < y + h;
    }
};
