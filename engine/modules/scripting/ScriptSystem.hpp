/*
** R-Type
** File description:
** ScriptSystem
*/

#pragma once
#include <memory>
#include <string>
#include <vector>
#include "ISystem.hpp"
#include "Script.hpp"

/**
 * @brief Runs the Python scripts attached to entities (Script component).
 *
 * All systems share one embedded Python interpreter, created by the first
 * ScriptSystem and kept for the life of the process. The GIL is taken around
 * every call into Python, so systems of several threads (one per game room)
 * can coexist; their scripts simply run one at a time.
 *
 * For each entity with a Script, the first update imports the module and
 * calls `create(entity)`, then every update calls `on_update(dt)` (seconds).
 * A script that raises is reported on stderr and disabled; it never
 * crashes the host. Scripts reach the ECS through the built-in `engine`
 * module (Entity, create_entity, destroy, is_alive, entity_count); a game
 * exposes its own components with PYBIND11_EMBEDDED_MODULE.
 *
 * Besides the scripts of the entities, a ScriptSystem runs *system modules* (addSystem()): a Python
 * module with a function `update(dt)` (and an optional `init()` called once before the first update)
 * that looks at the entities itself, through the components it needs. That is the usual ECS way:
 * the behavior is not attached to one entity but to every entity that has the components.
 */
class ScriptSystem : public ISystem {
public:
    /**
     * @param scriptsDir Directory added to Python's sys.path, where the script modules live.
     * @param group Only the entities whose Script has this group are run (see Script::group).
     */
    explicit ScriptSystem(const std::string& scriptsDir = "scripts", std::string group = "");
    ~ScriptSystem() override;

    void update(Registry& registry, Clock::Duration dt) override;

    /**
     * @brief Adds a system module, run at every update after the scripts of the entities.
     *
     * The module is imported at the first update, its `init()` (if any) is called, then `update(dt)` at
     * every update. One that raises is reported on stderr and no longer run.
     * @param module Python module found in the scripts directory.
     */
    void addSystem(const std::string& module);

    /**
     * @brief World being updated by the calling thread, for the bindings of a game.
     * @return The Registry passed to the running update().
     * @throws std::runtime_error outside of ScriptSystem::update().
     */
    static Registry& registry();

private:
    void load(Script& script, EntityHandle handle);

    /// A system module: the name, the imported module (type-erased, null until the first update) and its state.
    class SystemModule {
    public:
        std::string name;
        std::shared_ptr<void> module;
        bool failed = false;
    };
    void runSystem(SystemModule& system, double dt);

    std::string _group;
    std::vector<SystemModule> _systems;
};
  