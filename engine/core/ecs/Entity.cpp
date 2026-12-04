/*
** R-Type
** File description:
** Entity
*/

#include "Entity.hpp"

Entity::Entity(uint32_t id, uint32_t generation)
    : id(id), generation(generation)
{
}

EntityHandle Entity::handle() const
{
    return EntityHandle{id, generation};
}
