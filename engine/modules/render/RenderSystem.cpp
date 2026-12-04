/*
** R-Type
** File description:
** RenderSystem
*/

#include "RenderSystem.hpp"
#include "Rect.hpp"
#include "Sprite.hpp"
#include "Text.hpp"
#include <algorithm>
#include <utility>

/**
 * @brief Builds the system; Sprite, Text and Rect are the drawable types registered by default.
 *
 * @param renderer Backend used to draw; must outlive the system.
 * @param assets Optional texture cache (sprites refer to textures by registered name); must outlive the system.
 */
RenderSystem::RenderSystem(IRenderer& renderer, RessourceManager* assets)
    : _renderer(renderer), _assets(assets)
{
    addDrawable<Sprite>();
    addDrawable<Text>();
    addDrawable<Rect>();
    if (_assets)
        _assets->setLoader(AssetType::Texture,
            [this](const std::string& path) { return _renderer.loadTexture(path); },
            [this](uint32_t texture) { _renderer.unloadTexture(texture); });
}

/**
 * @brief Draws one frame: every registered drawable that has a Transform2D.
 *
 * Drawables are prepared (textures loaded), sorted by drawLayer() (same layer:
 * registry order), then drawn in a single beginFrame()/endFrame() pair.
 * Does nothing once the window is closed.
 *
 * @param registry The ECS world to read drawables and transforms from.
 */
void RenderSystem::update(Registry& registry, Clock::Duration)
{
    std::vector<std::pair<const IDrawable*, const Transform2D*>> items;

    _drawn = 0;
    if (!_renderer.isOpen())
        return;

    for (const std::type_index& type : _drawableTypes) {
        for (EntityHandle h : registry.getEntitiesWith({type, typeid(Transform2D)})) {
            auto* drawable = dynamic_cast<IDrawable*>(registry.getComponent(h, type));
            auto* transform = static_cast<const Transform2D*>(registry.getComponent(h, typeid(Transform2D)));

            auto* sprite = dynamic_cast<Sprite*>(drawable);
            bool managed = false;

            if (_assets) {
                auto* text = dynamic_cast<Text*>(drawable);

                if (text && _assets->has(AssetType::Font, text->font))
                    text->font = _assets->path(AssetType::Font, text->font);
                // Résolu à chaque frame : une texture déchargée puis rechargée est reprise sans rien faire.
                // Une url qui n'est pas un nom connu est un chemin : il est enregistré tel quel, pour que
                // le manager le charge une seule fois (échec compris) comme les autres.
                if (sprite && !sprite->url.empty()) {
                    if (!_assets->has(AssetType::Texture, sprite->url))
                        _assets->registerAsset(AssetType::Texture, sprite->url, sprite->url);
                    sprite->texture = _assets->get(AssetType::Texture, sprite->url);
                    managed = true;
                }
            }
            if (!managed)
                drawable->prepare(_renderer);
            if (drawable->ready())
                items.emplace_back(drawable, transform);
        }
    }

    std::stable_sort(items.begin(), items.end(),
        [](const auto& a, const auto& b) { return a.first->drawLayer() < b.first->drawLayer(); });

    _renderer.beginFrame();
    for (const auto& [drawable, transform] : items) {
        drawable->draw(_renderer, *transform);
        ++_drawn;
    }
    _renderer.endFrame();
}
