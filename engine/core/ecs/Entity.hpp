/*
** R-Type
** File description:
** Entity
*/

#pragma once
#include <cstdint>

/**
 * @brief Lightweight, safe reference to an entity, meant to be stored
 * across frames instead of raw pointers.
 *
 * A handle pairs an entity id with a generation counter. When an entity
 * is destroyed, its id is recycled but its generation is incremented, so
 * stale handles referring to the destroyed entity no longer resolve:
 * Registry::getEntity() returns nullptr for them.
 */
class EntityHandle {
public:
    uint32_t id = 0;          ///< Slot index of the entity in the Registry.
    uint32_t generation = 0;  ///< Generation of the slot, incremented on destruction.

    /**
     * @brief Compares two handles.
     *
     * @param other Handle to compare with.
     * @return true if both id and generation are equal.
     */
    bool operator==(const EntityHandle& other) const {
        return id == other.id && generation == other.generation;
    }

    /**
     * @brief Inverse of operator==.
     *
     * @param other Handle to compare with.
     * @return true if the handles differ.
     */
    bool operator!=(const EntityHandle& other) const { return !(*this == other); }
};

/**
 * @brief A game entity (ship, missile, monster...): just an identity.
 *
 * An Entity owns no data. Its components live in the Registry's
 * SparseArrays, indexed by the entity id. Entities are referenced through
 * the EntityHandle returned by handle().
 */
class Entity {
public:
    Entity() = default;

    /**
     * @brief Constructs an entity with the given identity.
     *
     * @param id Slot index of the entity.
     * @param generation Generation counter of the slot.
     */
    Entity(uint32_t id, uint32_t generation);

    /**
     * @brief Builds the handle referring to this entity.
     *
     * @return The EntityHandle matching this entity's current id and generation.
     */
    EntityHandle handle() const;

    uint32_t id = 0;          ///< Slot index of the entity in the Registry.
    uint32_t generation = 0;  ///< Generation of the slot, incremented on destruction.
};
