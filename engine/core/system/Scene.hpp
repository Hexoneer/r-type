/*
** R-Type
** File description:
** Scene
*/

#pragma once

#include "Scheduler.hpp"
#include "ecs/Registry.hpp"
#include <functional>
#include <nlohmann/json.hpp>
#include <string>
#include <unordered_map>
#include <vector>

/**
 * @brief One state of the game (a menu, a level...), described by a scene file.
 *
 * @code
 * {
 *   "name": "level1",
 *   "systems": ["Interpolation", "NameTag"],
 *   "music": "Flying Battery Zone Act 1"
 * }
 * @endcode
 *
 * "name" and "systems" are read by the engine: the systems are the names given to
 * Scheduler::addSceneSystem(), run only while the scene is the current one. Every other
 * field belongs to the game, which reads it in data (a music, the waves of a level...).
 */
class Scene {
public:
    std::string name;                 ///< Name of the scene, used by SceneManager::change().
    std::vector<std::string> systems; ///< Scene systems run while this scene is the current one.
    nlohmann::json data;   ///< The whole file.
    std::string path;      ///< File it was read from; empty for a scene built in the code.

    /**
     * @brief Reads a scene file.
     * @param path Path of the scene file.
     * @return The scene read.
     * @throws std::runtime_error If the file cannot be read, or "name" or "systems" is missing or invalid.
     */
    static Scene load(const std::string& path);

    /**
     * @brief Reads a list of scene files, {"scenes": ["scenes/level1.json", ...]}, in its order.
     *
     * Only the paths: each one is then read with load().
     * @param path Path of the list file.
     * @return The paths of the scene files, in order.
     * @throws std::runtime_error If the file cannot be read, or "scenes" is missing or empty.
     */
    static std::vector<std::string> loadList(const std::string& path);
};

/**
 * @brief Owns the scenes and switches between them, keeping the Scheduler on the systems of the current one.
 *
 * The game reacts to the changes with onEnter() / onExit(), from the fields of the scene file:
 *
 * @code
 * SceneManager scenes(scheduler);
 * scenes.onEnter([&audio](const Scene& scene, Registry&) { audio.playMusic(scene.data.at("music")); });
 * scenes.load("scenes/menu.json");
 * scenes.load("scenes/level1.json");
 * scenes.change("menu", registry);
 * @endcode
 */
class SceneManager {
public:
    /// Called with the scene entered or left and the ECS world.
    using Listener = std::function<void(const Scene&, Registry&)>;

    /// @brief Builds a manager with no scene.
    /// @param scheduler Scheduler whose scene systems follow the current scene.
    explicit SceneManager(Scheduler& scheduler) : _scheduler(scheduler) {}

    /**
     * @brief Reads a scene file and registers it under its "name" (replacing a scene of the same name).
     *
     * Call it after the systems are registered: each name of "systems" is checked.
     * @param path Path of the scene file.
     * @return The registered scene.
     * @throws std::runtime_error If the file is invalid or lists a system the Scheduler does not know.
     */
    const Scene& load(const std::string& path);

    /// @brief Registers a scene already built, checked like load().
    /// @param scene The scene to register.
    /// @return The registered scene.
    /// @throws std::runtime_error If the scene lists a system the Scheduler does not know.
    const Scene& add(Scene scene);

    /// @brief Adds a function called after a scene became the current one, in the order of registration.
    /// @param listener Function to call.
    void onEnter(Listener listener) { _onEnter.push_back(std::move(listener)); }

    /// @brief Adds a function called before the current scene is left, in the order of registration.
    /// @param listener Function to call.
    void onExit(Listener listener) { _onExit.push_back(std::move(listener)); }

    /**
     * @brief Leaves the current scene (onExit), then enters @p name (onEnter).
     *
     * Does nothing if @p name is already the current scene.
     * @param name Name of the scene to enter.
     * @param registry ECS world passed to the listeners.
     * @throws std::runtime_error If no scene has this name.
     */
    void change(const std::string& name, Registry& registry);

    /// @brief Name of the current scene.
    /// @return The name, empty before the first change().
    const std::string& current() const { return _current; }

    /// @brief Looks a scene up.
    /// @param name Name of the scene.
    /// @return The scene registered under @p name, nullptr if none.
    const Scene* find(const std::string& name) const;

private:
    Scheduler& _scheduler;
    std::unordered_map<std::string, Scene> _scenes;
    std::string _current;
    std::vector<Listener> _onEnter;
    std::vector<Listener> _onExit;
};
