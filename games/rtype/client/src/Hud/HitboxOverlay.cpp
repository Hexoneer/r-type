/*
** R-Type
** File description:
** HitboxOverlay
*/

#include "HitboxOverlay.hpp"
#include "../Scene/Scenes.hpp"
#include "Rect.hpp"
#include "Transform2D.hpp"
#include <algorithm>
#include <fstream>
#include <nlohmann/json.hpp>
#include <optional>

namespace {
    constexpr int LAYER = 9;               // over the game, under the menus drawn over it
    constexpr float LINE = 2.f;            // outline width

    std::array<uint8_t, 4> colorOf(const std::string &layer)
    {
        if (layer == "player")
            return {60, 255, 90, 255};
        if (layer == "monster")
            return {255, 60, 60, 255};
        if (layer == "missile")
            return {255, 240, 60, 255};
        if (layer == "enemy_missile")
            return {255, 150, 30, 255};
        return {150, 150, 255, 255};
    }
    const std::array<uint8_t, 4> WALL_FILL{255, 0, 255, 70};
    const std::array<uint8_t, 4> WALL_LINE{255, 0, 255, 200};
}

void HitboxOverlay::loadWalls(const nlohmann::json *level)
{
    _stage = level && level->contains("stage") ? (*level)["stage"].dump() : "";
    _walls.clear();
    _mapEntity.clear();
    if (_stage.empty() || !(*level)["stage"].is_object())
        return;
    const nlohmann::json &stage = (*level)["stage"];

    _mapEntity = stage.value("entity", "");
    if (!stage.contains("walls") || !stage["walls"].is_string())
        return;
    const float scale = stage.value("scale", 3.f);
    std::ifstream wallsFile(stage["walls"].get<std::string>());
    const nlohmann::json walls = nlohmann::json::parse(wallsFile, nullptr, false);

    if (!walls.is_object() || !walls.contains("rects"))
        return;
    for (const nlohmann::json &rect : walls["rects"])
        if (rect.is_array() && rect.size() == 4)
            _walls.push_back({rect[0].get<float>() * scale, rect[1].get<float>() * scale, rect[2].get<float>() * scale,
                              rect[3].get<float>() * scale});
}

void HitboxOverlay::addRect(Registry &registry, float x, float y, float w, float h, const std::array<uint8_t, 4> &color)
{
    if (_used == _pool.size()) {
        EntityHandle entity = registry.createEntity();

        registry.addComponent(entity, std::make_unique<Transform2D>(0.f, 0.f));
        registry.addComponent(entity, std::make_unique<Rect>(0.f, 0.f, LAYER));
        _pool.push_back(entity);
    }
    const EntityHandle entity = _pool[_used++];
    Transform2D *transform = registry.getComponent<Transform2D>(entity);
    Rect *rect = registry.getComponent<Rect>(entity);

    if (!transform || !rect)
        return;
    transform->x = x;
    transform->y = y;
    rect->width = w;
    rect->height = h;
    rect->r = color[0];
    rect->g = color[1];
    rect->b = color[2];
    rect->a = color[3];
}

void HitboxOverlay::addOutline(Registry &registry, float x, float y, float w, float h, const std::array<uint8_t, 4> &color)
{
    addRect(registry, x, y, w, LINE, color);
    addRect(registry, x, y + h - LINE, w, LINE, color);
    addRect(registry, x, y, LINE, h, color);
    addRect(registry, x + w - LINE, y, LINE, h, color);
}

void HitboxOverlay::clear(Registry &registry)
{
    for (EntityHandle entity : _pool)
        if (registry.isAlive(entity))
            registry.destroyEntity(entity);
    _pool.clear();
    _used = 0;
}

void HitboxOverlay::update(Registry &registry, Clock::Duration)
{
    if (!_profiler.visible()) {
        if (!_pool.empty())
            clear(registry);
        return;
    }
    // Destroyed with the entities of a scene that ended: made again when needed.
    std::erase_if(_pool, [&registry](EntityHandle entity) { return !registry.isAlive(entity); });
    // By its "stage": read again only when the map of the level changes.
    const nlohmann::json *level = _scenes.levelData();

    if ((level && level->contains("stage") ? (*level)["stage"].dump() : "") != _stage)
        loadWalls(level);
    _used = 0;
    std::optional<float> mapX;

    for (EntityHandle entity : registry.getEntitiesWith({typeid(NetHitbox), typeid(Transform2D)})) {
        const NetHitbox *box = registry.getComponent<NetHitbox>(entity);
        const Transform2D *transform = registry.getComponent<Transform2D>(entity);
        const float x = transform->x - box->offsetX;
        const float y = transform->y - box->offsetY;

        if (!_mapEntity.empty() && box->name == _mapEntity) {
            mapX = x;
            continue;   // the map: its walls are what collides
        }
        if (box->w <= 0.f || box->h <= 0.f || box->layer == "decor")
            continue;
        std::array<uint8_t, 4> color = colorOf(box->layer);

        if (box->parts.empty()) {
            addOutline(registry, x, y, box->w, box->h, color);
            continue;
        }
        for (const auto &[px, py, pw, ph] : box->parts)
            addOutline(registry, x + px, y + py, pw, ph, color);
        color[3] = 90;   // the outer box only sorts the collisions out: dimmed
        addOutline(registry, x, y, box->w, box->h, color);
    }
    if (mapX) {
        for (const Wall &wall : _walls) {
            const float x = *mapX + wall.x;

            if (x + wall.w < 0.f || x > _screenWidth)
                continue;
            addRect(registry, x, wall.y, wall.w, wall.h, WALL_FILL);
            addOutline(registry, x, wall.y, wall.w, wall.h, WALL_LINE);
        }
    }
    // The rectangles of the pool not used this frame are hidden.
    for (std::size_t i = _used; i < _pool.size(); ++i)
        if (Rect *rect = registry.getComponent<Rect>(_pool[i]))
            rect->a = 0;
}
