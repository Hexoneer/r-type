/*
** R-Type
** File description:
** CollisionSystem
*/

#include "CollisionSystem.hpp"
#include <algorithm>
#include <typeindex>
#include <utility>

void CollisionSystem::allow(int layerA, int layerB)
{
    _rules.insert({std::min(layerA, layerB), std::max(layerA, layerB)});
}

bool CollisionSystem::isAllowed(int layerA, int layerB) const
{
    return _rules.count({std::min(layerA, layerB), std::max(layerA, layerB)}) > 0;
}

void CollisionSystem::update(Registry& registry, Clock::Duration)
{
    _events.clear();

    std::vector<EntityHandle> handles = registry.getEntitiesWith({typeid(Rigidbody2D)});
    std::vector<const Rigidbody2D*> bodies;
    bodies.reserve(handles.size());
    for (EntityHandle h : handles)
        bodies.push_back(static_cast<const Rigidbody2D*>(registry.getComponent(h, typeid(Rigidbody2D))));

    for (std::size_t i = 0; i < handles.size(); ++i) {
        for (std::size_t j = i + 1; j < handles.size(); ++j) {
            const Rigidbody2D& ca = *bodies[i];
            const Rigidbody2D& cb = *bodies[j];
            if (!isAllowed(ca.layer, cb.layer) || !ca.overlaps(cb))
                continue;

            CollisionEvent ev{handles[i], handles[j], ca.layer, cb.layer};
            if (ev.layerA > ev.layerB) {
                std::swap(ev.a, ev.b);
                std::swap(ev.layerA, ev.layerB);
            }
            _events.push_back(ev);
            if (_bus)
                _bus->publish(ev);
        }
    }
}
