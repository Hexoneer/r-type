/*
** R-Type
** File description:
** IComponents
*/

#pragma once

/**
 * @brief Interface implemented by every ECS component.
 *
 * Components are passive data holders attached to an Entity. They are
 * stored polymorphically (unique_ptr<IComponents>) and looked up by
 * runtime type (std::type_index), so an entity can hold at most one
 * component of each type.
 */
class IComponents {
public:
    virtual ~IComponents() = default;
};
