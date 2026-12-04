/*
** R-Type
** File description:
** Registry
*/

#pragma once
#include <cstddef>
#include <algorithm>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <tuple>
#include <type_traits>
#include <typeindex>
#include <unordered_map>
#include <vector>

#include "Entity.hpp"
#include "IComponents.hpp"
#include "SparseArray.hpp"

/**
 * @brief The ECS world: owns every entity and provides the API used by
 * systems to create, query and destroy entities.
 *
 * Entities live in a slot table; destroyed ids are recycled with an
 * incremented generation so that stale EntityHandles stop resolving.
 * Components are not stored in the entities: the Registry keeps one
 * SparseArray per component type, indexed by entity id.
 * Systems query entities with getEntitiesWith() and access components
 * by static type (getComponent<T>()) or by runtime type (getComponent(h, type)):
 *
 * @code
 * EntityHandle e = registry.createEntity();
 * registry.emplaceComponent<Position>(e);
 *
 * for (EntityHandle h : registry.getEntitiesWith({typeid(Position), typeid(Velocity)})) {
 *     Position* pos = registry.getComponent<Position>(h);
 * }
 * @endcode
 */
class Registry {
public:
    /**
     * @brief Creates a new entity.
     *
     * The id is taken from the free list when possible, otherwise a new
     * slot is appended. The slot's generation is unchanged.
     *
     * @return Handle of the newly created entity.
     */
    EntityHandle createEntity();

    /**
     * @brief Creates an entity with an id imposed by the caller
     * (network replication: the id comes from the server).
     *
     * If an entity with this id is already alive, it is destroyed first.
     * The id is removed from the free list so that it is not reattributed
     * by a later createEntity().
     *
     * @param id Slot index to use.
     * @param generation Generation to assign to the slot (0 by default).
     * @return Handle of the created entity.
     */
    EntityHandle createEntityWithId(uint32_t id, uint32_t generation = 0);

    /**
     * @brief Destroys an entity: clears its components, marks its slot
     * free and increments its generation so that stale handles referring
     * to it no longer resolve.
     *
     * @param h Handle of the entity to destroy; invalid handles are ignored.
     */
    void destroyEntity(EntityHandle h);

    /**
     * @brief Checks whether a handle still refers to a living entity.
     *
     * @param h Handle to check.
     * @return true if @p h resolves to an alive entity.
     */
    bool isAlive(EntityHandle h) const;

    /**
     * @brief Resolves a handle into its entity.
     *
     * @param h Handle to resolve.
     * @return Pointer to the entity, or nullptr if the id is out of
     * range, the slot is dead, or the generation does not match.
     */
    Entity* getEntity(EntityHandle h);

    /**
     * @brief Resolves a handle into its entity (const overload).
     *
     * @param h Handle to resolve.
     * @return Const pointer to the entity, or nullptr if the id is out of
     * range, the slot is dead, or the generation does not match.
     */
    const Entity* getEntity(EntityHandle h) const;

    /**
     * @brief Returns the number of currently alive entities.
     *
     * @return Count of alive entities.
     */
    size_t entityCount() const { return _aliveCount; }

    /**
     * @brief Destroys every entity and resets the slot table.
     */
    void clear();

    /**
     * @brief Attaches a component to an entity, moving it into the storage
     * of its type.
     *
     * An entity holds at most one component per type: attaching a
     * component whose type is already present replaces the previous one.
     * The component is stored by its exact type: a pointer to a base class
     * holding a derived object is rejected.
     *
     * @param h Handle of the target entity.
     * @param component The component to attach; nullptr is ignored.
     * @return Pointer to the stored component, or nullptr if @p h is
     * invalid, @p component is null or its dynamic type is not T.
     */
    template <class T>
    T* addComponent(EntityHandle h, std::unique_ptr<T> component);

    /**
     * @brief Constructs a component in place on an entity.
     *
     * @param h Handle of the target entity.
     * @param args Arguments forwarded to the constructor of T.
     * @return Pointer to the stored component, or nullptr if @p h is invalid.
     */
    template <class T, class... Args>
    T* emplaceComponent(EntityHandle h, Args&&... args);

    /**
     * @brief Typed access to the storage of a component type, created on
     * first use. Index it with an entity id.
     *
     * Slots of dead entities are always empty, but the array is not
     * generation-aware: use getEntitiesWith() or isAlive() to filter.
     *
     * @return The SparseArray holding every T of the world.
     */
    template <class T>
    SparseArray<T>& getArray();

    /**
     * @brief Typed access to the storage of a component type (const).
     *
     * @return The SparseArray, or nullptr if no entity ever had a T.
     */
    template <class T>
    const SparseArray<T>* findArray() const;

    /**
     * @brief Retrieves a component by static type.
     *
     * @param h Handle of the target entity.
     * @return Pointer to the component, or nullptr if @p h is invalid or has none.
     */
    template <class T>
    T* getComponent(EntityHandle h);

    /**
     * @brief Retrieves a component by static type (const overload).
     *
     * @param h Handle of the target entity.
     * @return Pointer to the component, or nullptr if @p h is invalid or has none.
     */
    template <class T>
    const T* getComponent(EntityHandle h) const;

    /**
     * @brief Checks by static type whether an entity has a component.
     *
     * @param h Handle of the target entity.
     * @return true if the entity is alive and has a T.
     */
    template <class T>
    bool hasComponent(EntityHandle h) const { return getComponent<T>(h) != nullptr; }

    /**
     * @brief Removes a component by static type.
     *
     * @param h Handle of the target entity.
     */
    template <class T>
    void removeComponent(EntityHandle h) { removeComponent(h, typeid(T)); }

    /**
     * @brief Removes the component of the given type from an entity, if any.
     *
     * @param h Handle of the target entity.
     * @param type Runtime type of the component to remove.
     */
    void removeComponent(EntityHandle h, std::type_index type);

    /**
     * @brief Checks whether an entity has a component of the given type.
     *
     * @param h Handle of the target entity.
     * @param type Runtime type of the component to look for.
     * @return true if the entity is alive and has such a component.
     */
    bool hasComponent(EntityHandle h, std::type_index type) const;

    /**
     * @brief Retrieves the component of the given type from an entity.
     *
     * @param h Handle of the target entity.
     * @param type Runtime type of the component to look for.
     * @return Pointer to the component, or nullptr if the entity is
     * invalid or has none of that type.
     */
    IComponents* getComponent(EntityHandle h, std::type_index type);

    /**
     * @brief Retrieves the component of the given type (const overload).
     *
     * @param h Handle of the target entity.
     * @param type Runtime type of the component to look for.
     * @return Pointer to the component, or nullptr if the entity is
     * invalid or has none of that type.
     */
    const IComponents* getComponent(EntityHandle h, std::type_index type) const;

    /**
     * @brief Queries the world for entities owning a set of component types.
     *
     * @param types Component types the entity must have all of.
     * @return Handles of every alive entity owning every listed type,
     * in slot order.
     */
    std::vector<EntityHandle> getEntitiesWith(std::initializer_list<std::type_index> types) const;

    /**
     * @brief Calls @p fn on every alive entity owning all the listed types,
     * without allocating (unlike getEntitiesWith()).
     *
     * @code
     * registry.each<Gun, Rigidbody2D>([](EntityHandle h, Gun& gun, Rigidbody2D& body) { ... });
     * @endcode
     *
     * Do not create or destroy entities, nor add components of the listed
     * types, from inside @p fn: the arrays may be reallocated.
     *
     * @param fn Callable taking (EntityHandle, Ts&...).
     */
    template <class... Ts, class F>
    void each(F&& fn);

private:
    /// Type-erased view of a SparseArray<T>, so the Registry can hold them all in one map.
    class IComponentArray {
    public:
        virtual ~IComponentArray() = default;
        virtual void erase(size_t id) = 0;
        virtual bool has(size_t id) const = 0;
        virtual size_t size() const = 0;
        virtual IComponents* raw(size_t id) = 0;
        virtual const IComponents* raw(size_t id) const = 0;
    };

    template <class T>
    class ComponentArray final : public IComponentArray {
    public:
        void erase(size_t id) override { data.erase(id); }
        bool has(size_t id) const override { return data.has(id); }
        size_t size() const override { return data.size(); }
        IComponents* raw(size_t id) override { return data.get(id); }
        const IComponents* raw(size_t id) const override { return data.get(id); }

        SparseArray<T> data;
    };

    /// Array of a component type, or nullptr if no entity ever had that type.
    IComponentArray* arrayOf(std::type_index type);
    const IComponentArray* arrayOf(std::type_index type) const;

    std::unordered_map<std::type_index, std::unique_ptr<IComponentArray>> _components;
    std::vector<Entity> _entities;
    std::vector<bool> _alive;
    std::vector<uint32_t> _free;
    size_t _aliveCount = 0;
};

template <class T>
SparseArray<T>& Registry::getArray()
{
    static_assert(std::is_base_of_v<IComponents, T>, "a component must derive from IComponents");
    auto& slot = _components[typeid(T)];

    if (!slot)
        slot = std::make_unique<ComponentArray<T>>();
    return static_cast<ComponentArray<T>&>(*slot).data;
}

template <class T>
const SparseArray<T>* Registry::findArray() const
{
    const IComponentArray* array = arrayOf(typeid(T));

    return array ? &static_cast<const ComponentArray<T>&>(*array).data : nullptr;
}

template <class T, class... Args>
T* Registry::emplaceComponent(EntityHandle h, Args&&... args)
{
    if (!isAlive(h))
        return nullptr;
    return &getArray<T>().emplaceAt(h.id, std::forward<Args>(args)...);
}

template <class T>
T* Registry::addComponent(EntityHandle h, std::unique_ptr<T> component)
{
    if (!component || typeid(*component) != typeid(T))
        return nullptr;
    return emplaceComponent<T>(h, std::move(*component));
}

template <class T>
T* Registry::getComponent(EntityHandle h)
{
    return const_cast<T*>(std::as_const(*this).getComponent<T>(h));
}

template <class T>
const T* Registry::getComponent(EntityHandle h) const
{
    const SparseArray<T>* array = isAlive(h) ? findArray<T>() : nullptr;

    return array ? array->get(h.id) : nullptr;
}

template <class... Ts, class F>
void Registry::each(F&& fn)
{
    size_t limit = _entities.size();
    auto arrays = std::tie(getArray<Ts>()...);

    ((limit = std::min(limit, getArray<Ts>().size())), ...);
    for (size_t id = 0; id < limit; ++id) {
        if (!_alive[id] || !(getArray<Ts>().has(id) && ...))
            continue;
        std::apply([&](auto&... a) { fn(_entities[id].handle(), *a.get(id)...); }, arrays);
    }
}
