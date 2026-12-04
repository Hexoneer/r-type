/*
** R-Type
** File description:
** ComponentsRegistration
*/

// Names under which the components of R-Type can be used in entities.json. This is the only place linking
// one of its JSON names to a C++ type: the prefab loader (Parser) knows no component. A new component = one
// line here. Rigidbody2D and Velocity come from the engine (physics::registerComponents, called by
// physics::loadEntities).
#include "Parser.hpp"
#include "components/Gun.hpp"
#include "components/Life.hpp"
#include "components/Owner.hpp"
#include "components/Reward.hpp"

namespace {
    using namespace parsing;

    const bool registered[] = {
        Parser::define<Life>("Life", required<int>("hp")),
        Parser::define<Gun>("Gun", optional("cooldown", 1.f), optional("min", 1.5f), optional("max", 3.f)),
        Parser::define<Reward>("Reward", required<uint32_t>("points")),
        Parser::define<Owner>("Owner", required<uint8_t>("player_id")),
    };
}
