/*
** R-Type
** File description:
** RenderSystem
*/

#pragma once

#include <cstddef>
#include <type_traits>
#include <typeindex>
#include <vector>
#include "ressource/RessourceManager.hpp"
#include "system/ISystem.hpp"
#include "IDrawable.hpp"
#include "IRenderer.hpp"
#include "Transform2D.hpp"

/**
 * @brief Draws every drawable component (see addDrawable()) by increasing layer,
 * at the Transform2D of its entity.
 */
class RenderSystem : public ISystem {
public:
    /**
     * @brief Builds the system.
     *
     * With @p assets, a Sprite whose url is a registered texture name is resolved by the
     * RessourceManager, and a Text whose font is a registered font name gets its path;
     * otherwise url / font are file paths.
     *
     * @param renderer Backend that draws.
     * @param assets Asset cache (optional).
     */
    RenderSystem(IRenderer& renderer, RessourceManager* assets = nullptr);
    ~RenderSystem() override = default;

    /// @brief Adds a component type to draw.
    /// @tparam T A type deriving from IDrawable (Sprite, Text, Rect...).
    template <typename T>
    void addDrawable()
    {
        static_assert(std::is_base_of_v<IDrawable, T>, "T must derive from IDrawable");
        _drawableTypes.push_back(typeid(T));
    }

    /// @brief Draws one frame.
    /// @param registry The ECS world.
    /// @param dt Duration of the frame.
    void update(Registry& registry, Clock::Duration dt) override;

    /// @brief Number of drawables drawn by the last update() (profiling).
    /// @return The count.
    size_t drawnCount() const { return _drawn; }

private:
    IRenderer& _renderer;
    RessourceManager* _assets;
    std::vector<std::type_index> _drawableTypes;
    size_t _drawn = 0;
};
