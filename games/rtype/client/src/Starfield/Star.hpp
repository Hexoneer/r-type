/*
** Star
** File description:
** Star
*/

#ifndef STAR_HPP_
#define STAR_HPP_

#include "ecs/IComponents.hpp"

/// @brief Background star, scrolling to the left.
class Star : public IComponents {
    public:
        /// @brief Builds a star.
        /// @param speed Scrolling speed, in pixels per second.
        explicit Star(float speed = 0.f) : speed(speed) {}
        ~Star() override = default;

        float speed;   ///< Scrolling speed to the left, in pixels per second.
};

#endif /* !STAR_HPP_ */
