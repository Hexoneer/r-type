/*
** R-Type
** File description:
** ClientBindings
*/

// Python module `client`: what a client script (scripts/client/*.py) can do on screen and in the speakers.
#ifdef RTYPE_SCRIPTING

#include "ConsoleSystem.hpp"
#include "ScriptSystem.hpp"
#include <pybind11/embed.h>

namespace py = pybind11;
using rtype::client::ConsoleSystem;

PYBIND11_EMBEDDED_MODULE(client, m)
{
    m.def("play_sound", [](const std::string &name) { return ConsoleSystem::current().playSound(name); });
    m.def("show_sprite", [](const std::string &name, float x, float y, float seconds) {
        return ConsoleSystem::current().showSprite(ScriptSystem::registry(), name, x, y, seconds);
    }, py::arg("name"), py::arg("x"), py::arg("y"), py::arg("seconds") = ConsoleSystem::SPRITE_DURATION);
}

#endif
