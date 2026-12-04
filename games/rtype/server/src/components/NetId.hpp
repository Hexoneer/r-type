/*
** R-Type
** File description:
** NetId
*/

#pragma once
#include "ecs/IComponents.hpp"
#include "protocol/Messages.hpp"
#include <cstdint>

/**
 * @brief Identity of an entity on the network.
 *
 * The id sent to the clients is not the Registry slot (slots are recycled):
 * players use their player id (0..3), every other entity a growing counter.
 */
class NetId : public IComponents {
public:
    /// @brief Builds the network identity.
    /// @param id Id sent to the clients.
    /// @param kind Its entity in entities.json.
    NetId(uint32_t id, rtype::protocol::EntityKind kind) : id(id), kind(kind) {}
    ~NetId() override = default;

    uint32_t id;   ///< Id sent to the clients.
    rtype::protocol::EntityKind kind;   ///< Its entity in entities.json (its position in the file: Parser::index()).
};
