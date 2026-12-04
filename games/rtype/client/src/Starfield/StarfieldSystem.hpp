/*
** StarfieldSystem
** File description:
** StarfieldSystem
*/

#ifndef STARFIELDSYSTEM_HPP_
#define STARFIELDSYSTEM_HPP_

#include "system/ISystem.hpp"
#include "../Visuals/Visuals.hpp"
#include <random>

/**
 * @brief Star field: the star layers of visuals.json scroll to the left, the far ones slower and darker
 * (depth effect). Timed with dt, not with the frame rate.
 */
class StarfieldSystem : public ISystem {
    public:
        /// @brief Builds the system.
        /// @param width Width of the screen.
        /// @param height Height of the screen.
        /// @param visuals Gives the star layers.
        StarfieldSystem(float width, float height, const rtype::client::Visuals &visuals);
        ~StarfieldSystem() override = default;

        /// @brief Creates the stars of every layer at random places.
        /// @param registry ECS world of the client.
        void spawn(Registry &registry);
        /// @brief Scrolls the stars; a star leaving on the left comes back on the right.
        /// @param registry ECS world of the client.
        /// @param dt Duration of the tick.
        void update(Registry &registry, Clock::Duration dt) override;

    private:
        float randomBetween(float min, float max);

        const rtype::client::Visuals &_visuals;
        float _width;
        float _height;
        std::mt19937 _rng;
};

#endif /* !STARFIELDSYSTEM_HPP_ */
