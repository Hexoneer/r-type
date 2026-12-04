/*
** Engine
** File description:
** GameRunner
*/

#pragma once

#include <string>

/**
 * @brief Runs a game that is only data: a folder with a game.json, JSON entity templates and Python scripts.
 *
 * The runner builds the engine from game.json and runs it until the window is closed or a script calls
 * `ecs.quit()`. The game needs no C++ of its own.
 *
 * @code
 * {
 *   "window":     { "title": "My game", "width": 480, "height": 800 },     // none: no window, no sound, no keys
 *   "assets":     [ { "type": "texture", "dir": "assets/sprites", "extensions": [".png"] } ],
 *   "preload":    ["texture", "sound"],                                     // asset types loaded at start
 *   "controls":   { "left": ["LEFT", "A"], "start": ["SPACE"] },             // action -> keys
 *   "components": { "Jumper": { "gravity": 1800 }, "Platform": {} },         // the components of the game, with defaults
 *   "scripts":    { "dir": "scripts",
 *                   "systems": [ { "module": "gravity", "phase": "Logic" } ] }, // Python modules with update(dt)
 *   "entities":   "entities.json",                                           // templates, and their layers / collisions
 *   "start":      ["Background", "Player"]                                    // templates spawned at start
 * }
 * @endcode
 *
 * Phases are "Input", "Logic", "Physics" (after the collisions of the tick) and "Render". Inside a phase
 * the systems run in the order of the file. See ecs_scripting/EcsScripting.hpp for what the scripts can do.
 */
namespace runtime {

    /// @brief How to run.
    class Options {
    public:
        std::string gameDir;     ///< Folder of the game; the paths of game.json are relative to it.
        bool headless = false;   ///< No window, no sound and no keys, even if game.json has a window.
        long maxFrames = 0;      ///< Stop after this many frames (0: never). Reaching it without a quit is an error (code 3).
    };

    /// @brief Runs the game.
    /// @param options Folder and options.
    /// @return 0 when the game ended by itself or by its window, 3 when maxFrames was reached, 84 on an error (printed).
    int run(const Options& options);
}
