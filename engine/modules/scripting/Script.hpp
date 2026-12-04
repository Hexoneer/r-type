/*
** R-Type
** File description:
** Script
*/

#pragma once
#include <memory>
#include <string>
#include "IComponents.hpp"

/**
 * @brief Attaches a Python script to an entity.
 *
 * @p module is the name of a Python module found in the scripts directory
 * of the ScriptSystem (scripts/wave1.py -> "wave1"). The module must define
 * `create(entity)` returning an object with an `on_update(dt)` method.
 * The ScriptSystem fills @p instance the first time it sees the component.
 *
 * Only the ScriptSystem built for the same @p group runs it, which lets a game
 * run its scripts at several points of the tick (one ScriptSystem per phase).
 */
class Script : public IComponents {
public:
    /// @brief Attaches a Python module to the entity.
    /// @param moduleName Python module to load.
    /// @param group Name of the ScriptSystem that runs it ("" for the default one).
    explicit Script(std::string moduleName, std::string group = "")
        : module(std::move(moduleName)), group(std::move(group)) {}

    std::string module;                              ///< Python module to load.
    std::string group;                               ///< Name of the ScriptSystem that runs it ("" for the default one).
    std::shared_ptr<void> instance;                  ///< Python object returned by create() (type-erased), null until loaded.
    bool failed = false;                             ///< Set after an error: the script is no longer run.
};
