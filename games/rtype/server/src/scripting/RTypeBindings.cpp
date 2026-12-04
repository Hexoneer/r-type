/*
** R-Type
** File description:
** RTypeBindings
*/

// Python module `rtype`: the R-Type components and queries scripts can use.
// References returned to Python are only valid during the current on_update():
// a script must not keep them, nor create or destroy entities while it holds them.
#ifdef RTYPE_SCRIPTING

#include "ScriptSystem.hpp"
#include "Rigidbody2D.hpp"
#include "Velocity.hpp"
#include "components/Gun.hpp"
#include "components/Life.hpp"
#include "components/Owner.hpp"
#include "components/Reward.hpp"
#include <pybind11/embed.h>
#include <pybind11/stl.h>
#include <vector>

namespace py = pybind11;

PYBIND11_EMBEDDED_MODULE(rtype, m)
{
    py::class_<Life>(m, "Life")
        .def_readwrite("hp", &Life::hp)
        .def_readwrite("invincible", &Life::invincible);

    py::class_<Gun>(m, "Gun")
        .def_readwrite("cooldown", &Gun::cooldown)
        .def_readwrite("min", &Gun::min)
        .def_readwrite("max", &Gun::max);

    py::class_<Reward>(m, "Reward").def_readwrite("points", &Reward::points);
    py::class_<Owner>(m, "Owner").def_readwrite("player_id", &Owner::playerId);

    py::class_<Velocity>(m, "Velocity")
        .def_readwrite("speed", &Velocity::speed)
        .def_readwrite("gravity", &Velocity::gravity)
        .def_readwrite("acceleration", &Velocity::acceleration)
        .def_readwrite("slow", &Velocity::slow)
        .def("advance", &Velocity::advance);

    py::class_<Rigidbody2D>(m, "Body")
        .def_property("x", [](Rigidbody2D& b) { return b.box.x; }, [](Rigidbody2D& b, float v) { b.box.x = v; })
        .def_property("y", [](Rigidbody2D& b) { return b.box.y; }, [](Rigidbody2D& b, float v) { b.box.y = v; })
        .def_property("w", [](Rigidbody2D& b) { return b.box.w; }, [](Rigidbody2D& b, float v) { b.box.w = v; })
        .def_property("h", [](Rigidbody2D& b) { return b.box.h; }, [](Rigidbody2D& b, float v) { b.box.h = v; })
        .def_readwrite("layer", &Rigidbody2D::layer);


    m.def("get_life", [](EntityHandle h) { return ScriptSystem::registry().getComponent<Life>(h); },
          py::return_value_policy::reference);
    m.def("get_gun", [](EntityHandle h) { return ScriptSystem::registry().getComponent<Gun>(h); },
          py::return_value_policy::reference);
    m.def("get_body", [](EntityHandle h) { return ScriptSystem::registry().getComponent<Rigidbody2D>(h); },
          py::return_value_policy::reference);
    m.def("get_reward", [](EntityHandle h) { return ScriptSystem::registry().getComponent<Reward>(h); },
          py::return_value_policy::reference);
    m.def("get_owner", [](EntityHandle h) { return ScriptSystem::registry().getComponent<Owner>(h); },
          py::return_value_policy::reference);
    m.def("get_velocity", [](EntityHandle h) { return ScriptSystem::registry().getComponent<Velocity>(h); },
          py::return_value_policy::reference);

    m.def("lives", [] {
        std::vector<Life*> out;

        ScriptSystem::registry().each<Life>([&](EntityHandle, Life& life) { out.push_back(&life); });
        return out;
    }, py::return_value_policy::reference);

    // Entities, not components: a script can then destroy them while looping, and ask for the
    // components it needs one at a time with get_*().
    m.def("moving", [](int layer) {
        std::vector<EntityHandle> out;

        ScriptSystem::registry().each<Rigidbody2D, Velocity>([&](EntityHandle h, Rigidbody2D& b, Velocity&) {
            if (b.layer == layer)
                out.push_back(h);
        });
        return out;
    });
    // Every entity of a layer, moving or not (the turrets...).
    m.def("on_layer", [](int layer) {
        std::vector<EntityHandle> out;

        ScriptSystem::registry().each<Rigidbody2D>([&](EntityHandle h, Rigidbody2D& b) {
            if (b.layer == layer)
                out.push_back(h);
        });
        return out;
    });
    m.def("guns", [] {
        std::vector<EntityHandle> out;

        ScriptSystem::registry().each<Gun, Rigidbody2D>([&](EntityHandle h, Gun&, Rigidbody2D&) { out.push_back(h); });
        return out;
    });
}

#endif
