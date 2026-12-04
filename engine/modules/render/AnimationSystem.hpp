/*
** R-Type
** File description:
** AnimationSystem
*/

#pragma once

#include "system/ISystem.hpp"

/**
 * @brief Advances every Animation and copies its current frame into the Sprite of
 * the same entity.
 *
 * Register it before the RenderSystem (Phase::Logic).
 */
class AnimationSystem : public ISystem {
public:
    /// @brief Builds the system.
    AnimationSystem() = default;
    ~AnimationSystem() override = default;

    /// @brief Advances the animations by @p dt.
    /// @param registry The ECS world.
    /// @param dt Duration of the tick.
    void update(Registry& registry, Clock::Duration dt) override;
};
