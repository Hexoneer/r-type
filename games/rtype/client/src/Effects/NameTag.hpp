/*
** NameTag
** File description:
** NameTag
*/

#ifndef NAMETAG_HPP_
#define NAMETAG_HPP_

#include "ecs/IComponents.hpp"
#include "ecs/Registry.hpp"

/// @brief Text that follows a ship, centered above it: the username of its player.
class NameTag : public IComponents {
    public:
        /// @brief Builds the tag.
        /// @param target Ship followed.
        explicit NameTag(EntityHandle target) : target(target) {}
        ~NameTag() override = default;

        EntityHandle target;   ///< Ship followed.
};

#endif /* !NAMETAG_HPP_ */
