/*
** R-Type
** File description:
** ScriptSystem
*/

#include "ScriptSystem.hpp"

#include <pybind11/embed.h>

#include <iostream>
#include <mutex>
#include <stdexcept>
#include <utility>

namespace py = pybind11;

namespace {

// World seen by the Python functions: set by update() on the thread that runs it.
thread_local Registry* g_registry = nullptr;

Registry& world()
{
    return ScriptSystem::registry();
}

// One interpreter per process, never finalized (components may be destroyed after any system).
// The thread that creates it releases the GIL, so every thread then takes it with gil_scoped_acquire.
void startInterpreter()
{
    static std::once_flag once;

    std::call_once(once, [] {
        py::initialize_interpreter();
        PyEval_SaveThread();
    });
}

void releaseInstance(py::object* instance)
{
    py::gil_scoped_acquire gil;
    delete instance;
}

void report(const std::string& module, const char* what)
{
    std::cerr << "[script " << module << "] " << what << std::endl;
}

} // namespace

PYBIND11_EMBEDDED_MODULE(engine, m)
{
    py::class_<EntityHandle>(m, "Entity")
        .def_readonly("id", &EntityHandle::id)
        .def_readonly("generation", &EntityHandle::generation)
        .def("__eq__", [](const EntityHandle& a, const EntityHandle& b) { return a == b; })
        .def("__hash__", [](const EntityHandle& h) { return (std::size_t(h.generation) << 32) | h.id; })
        .def("__repr__", [](const EntityHandle& h) {
            return "Entity(" + std::to_string(h.id) + ", gen " + std::to_string(h.generation) + ")";
        });

    m.def("create_entity", []() { return world().createEntity(); });
    m.def("destroy", [](EntityHandle h) { world().destroyEntity(h); });
    m.def("is_alive", [](EntityHandle h) { return world().isAlive(h); });
    m.def("entity_count", []() { return world().entityCount(); });
}

ScriptSystem::ScriptSystem(const std::string& scriptsDir, std::string group) : _group(std::move(group))
{
    startInterpreter();
    py::gil_scoped_acquire gil;
    py::module_::import("engine");   // registers the Entity type before any cast to Python

    py::list path = py::module_::import("sys").attr("path");
    py::str dir(scriptsDir);
    if (!path.contains(dir))
        path.append(dir);
}

ScriptSystem::~ScriptSystem() = default;

Registry& ScriptSystem::registry()
{
    if (!g_registry)
        throw std::runtime_error("no world available outside of ScriptSystem::update()");
    return *g_registry;
}

void ScriptSystem::load(Script& script, EntityHandle handle)
{
    try {
        py::object created = py::module_::import(script.module.c_str()).attr("create")(handle);

        if (!py::hasattr(created, "on_update"))
            throw std::runtime_error("the object returned by create() has no on_update(dt)");
        script.instance = std::shared_ptr<py::object>(new py::object(std::move(created)), releaseInstance);
    } catch (const std::exception& e) {
        report(script.module, e.what());
        script.failed = true;
    }
}

void ScriptSystem::addSystem(const std::string& module)
{
    _systems.push_back({module, nullptr, false});
}

void ScriptSystem::runSystem(SystemModule& system, double dt)
{
    try {
        if (!system.module) {
            py::object module = py::module_::import(system.name.c_str());

            if (!py::hasattr(module, "update"))
                throw std::runtime_error("the module has no update(dt)");
            system.module = std::shared_ptr<py::object>(new py::object(module), releaseInstance);
            if (py::hasattr(module, "init"))
                module.attr("init")();
        }
        static_cast<py::object*>(system.module.get())->attr("update")(dt);
    } catch (const std::exception& e) {
        report(system.name, e.what());
        system.failed = true;
    }
}

void ScriptSystem::update(Registry& registry, Clock::Duration dt)
{
    py::gil_scoped_acquire gil;

    g_registry = &registry;
    // Scripts may create or destroy entities: iterate on a snapshot, not on the arrays.
    for (EntityHandle h : registry.getEntitiesWith({typeid(Script)})) {
        Script* script = registry.getComponent<Script>(h);

        if (!script || script->failed || script->group != _group)
            continue;
        if (!script->instance)
            load(*script, h);
        if (!script->instance)
            continue;

        // Copies kept alive on purpose: the script may invalidate `script` (new entity, destroy itself).
        auto instance = std::static_pointer_cast<py::object>(script->instance);
        std::string module = script->module;
        try {
            instance->attr("on_update")(dt.count());
        } catch (const std::exception& e) {
            report(module, e.what());
            if (Script* again = registry.getComponent<Script>(h))
                again->failed = true;
        }
    }
    for (SystemModule& system : _systems)
        if (!system.failed)
            runSystem(system, dt.count());
    g_registry = nullptr;
}
