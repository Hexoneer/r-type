/*
** StarfieldSystem
** File description:
** StarfieldSystem
*/

#include "StarfieldSystem.hpp"
#include "Star.hpp"
#include "Rect.hpp"
#include "Transform2D.hpp"
#include <cstdint>
#include <memory>

StarfieldSystem::StarfieldSystem(float width, float height, const rtype::client::Visuals &visuals)
    : _visuals(visuals), _width(width), _height(height), _rng(std::random_device{}())
{
}

float StarfieldSystem::randomBetween(float min, float max)
{
    return std::uniform_real_distribution<float>(min, max)(_rng);
}

void StarfieldSystem::spawn(Registry &registry)
{
    for (const rtype::client::StarLayerVisual &layer : _visuals.stars) {
        for (int i = 0; i < layer.count; ++i) {
            EntityHandle star = registry.createEntity();
            auto rect = std::make_unique<Rect>(layer.size, layer.size, _visuals.starLayer);

            rect->r = layer.shade;
            rect->g = layer.shade;
            rect->b = layer.shade;
            registry.addComponent(star, std::move(rect));
            registry.addComponent(star, std::make_unique<Star>(layer.speed));
            registry.addComponent(star, std::make_unique<Transform2D>(
                randomBetween(0.f, _width), randomBetween(0.f, _height)));
        }
    }
}

void StarfieldSystem::update(Registry &registry, Clock::Duration dt)
{
    registry.each<Star, Rect, Transform2D>([&](EntityHandle, Star &star, Rect &rect, Transform2D &transform) {
        transform.x -= star.speed * dt.count();
        // Sortie à gauche : elle revient à droite, à une autre hauteur.
        if (transform.x + rect.width < 0.f) {
            transform.x += _width + rect.width;
            transform.y = randomBetween(0.f, _height);
        }
    });
}
