/*
** NameTagSystem
** File description:
** NameTagSystem
*/

#ifndef NAMETAGSYSTEM_HPP_
#define NAMETAGSYSTEM_HPP_

#include "system/ISystem.hpp"

/**
 * @brief Places each NameTag above its ship.
 *
 * Runs in Phase::Render, after the InterpolationSystem has moved the ships and before the RenderSystem draws.
 */
class NameTagSystem : public ISystem {
    public:
        /// @brief Builds the system.
        /// @param gap Pixels between the bottom of a name and the top of its ship (visuals.json "name_tags").
        explicit NameTagSystem(float gap = 4.f) : _gap(gap) {}
        ~NameTagSystem() override = default;

        /// @brief Runs the system for one tick.
        /// @param registry ECS world of the client.
        /// @param dt Duration of the tick.
        void update(Registry &registry, Clock::Duration dt) override;

    private:
        float _gap;
};

#endif /* !NAMETAGSYSTEM_HPP_ */
