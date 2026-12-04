/*
** R-Type
** File description:
** Registry
*/

#include "Registry.hpp"
#include <algorithm>
#include <utility>

EntityHandle Registry::createEntity()
{
    uint32_t id;

    if (!_free.empty()) {
        id = _free.back();
        _free.pop_back();
    } else {
        id = static_cast<uint32_t>(_entities.size());
        _entities.emplace_back(id, 0);
        _alive.push_back(false);
    }
    _alive[id] = true;
    ++_aliveCount;
    return _entities[id].handle();
}

EntityHandle Registry::createEntityWithId(uint32_t id, uint32_t generation)
{
    while (_entities.size() <= id) {
        _entities.emplace_back(static_cast<uint32_t>(_entities.size()), 0);
        _alive.push_back(false);
    }
    if (_alive[id])
        destroyEntity(_entities[id].handle());
    // L'id est peut-être dans la free-list : on le retire pour ne pas le réattribuer.
    _free.erase(std::remove(_free.begin(), _free.end(), id), _free.end());
    _entities[id].generation = generation;
    _alive[id] = true;
    ++_aliveCount;
    return _entities[id].handle();
}

void Registry::destroyEntity(EntityHandle h)
{
    Entity* e = getEntity(h);

    if (!e) return;
    for (auto& [type, array] : _components)
        array->erase(h.id);
    _alive[h.id] = false;
    ++e->generation;
    _free.push_back(h.id);
    --_aliveCount;
}

bool Registry::isAlive(EntityHandle h) const
{
    return getEntity(h) != nullptr;
}

Entity* Registry::getEntity(EntityHandle h)
{
    return const_cast<Entity*>(std::as_const(*this).getEntity(h));
}

const Entity* Registry::getEntity(EntityHandle h) const
{
    if (h.id >= _entities.size() || !_alive[h.id] || _entities[h.id].generation != h.generation)
        return nullptr;
    return &_entities[h.id];
}

void Registry::clear()
{
    _components.clear();
    _entities.clear();
    _alive.clear();
    _free.clear();
    _aliveCount = 0;
}

Registry::IComponentArray* Registry::arrayOf(std::type_index type)
{
    auto it = _components.find(type);
    return it == _components.end() ? nullptr : it->second.get();
}

const Registry::IComponentArray* Registry::arrayOf(std::type_index type) const
{
    auto it = _components.find(type);
    return it == _components.end() ? nullptr : it->second.get();
}

void Registry::removeComponent(EntityHandle h, std::type_index type)
{
    if (!isAlive(h))
        return;
    if (IComponentArray* array = arrayOf(type))
        array->erase(h.id);
}

bool Registry::hasComponent(EntityHandle h, std::type_index type) const
{
    return getComponent(h, type) != nullptr;
}

IComponents* Registry::getComponent(EntityHandle h, std::type_index type)
{
    return const_cast<IComponents*>(std::as_const(*this).getComponent(h, type));
}

const IComponents* Registry::getComponent(EntityHandle h, std::type_index type) const
{
    const IComponentArray* array = isAlive(h) ? arrayOf(type) : nullptr;
    return array ? array->raw(h.id) : nullptr;
}

std::vector<EntityHandle> Registry::getEntitiesWith(std::initializer_list<std::type_index> types) const
{
    std::vector<const IComponentArray*> arrays;
    std::vector<EntityHandle> result;
    size_t limit = _entities.size();

    for (std::type_index t : types) {
        const IComponentArray* array = arrayOf(t);
        if (!array)
            return result;
        limit = std::min(limit, array->size());
        arrays.push_back(array);
    }
    for (size_t id = 0; id < limit; ++id) {
        if (!_alive[id]) continue;
        bool ok = std::all_of(arrays.begin(), arrays.end(),
            [&](const IComponentArray* a) { return a->has(id); });
        if (ok)
            result.push_back(_entities[id].handle());
    }
    return result;
}
