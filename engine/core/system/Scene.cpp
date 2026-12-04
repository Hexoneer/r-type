/*
** R-Type
** File description:
** Scene
*/

#include "Scene.hpp"
#include <fstream>
#include <stdexcept>
#include <unordered_set>

Scene Scene::load(const std::string& path)
{
    std::ifstream file(path);

    if (!file)
        throw std::runtime_error(path + ": cannot open scene file");
    Scene scene;

    try {
        scene.data = nlohmann::json::parse(file);
        scene.name = scene.data.at("name").get<std::string>();
        scene.systems = scene.data.at("systems").get<std::vector<std::string>>();
    } catch (const nlohmann::json::exception& e) {
        throw std::runtime_error(path + ": " + e.what());
    }
    if (scene.name.empty())
        throw std::runtime_error(path + ": empty scene name");
    scene.path = path;
    return scene;
}

std::vector<std::string> Scene::loadList(const std::string& path)
{
    std::ifstream file(path);

    if (!file)
        throw std::runtime_error(path + ": cannot open scene list");
    std::vector<std::string> scenes;

    try {
        scenes = nlohmann::json::parse(file).at("scenes").get<std::vector<std::string>>();
    } catch (const nlohmann::json::exception& e) {
        throw std::runtime_error(path + ": " + e.what());
    }
    if (scenes.empty())
        throw std::runtime_error(path + ": empty scene list");
    return scenes;
}

const Scene& SceneManager::load(const std::string& path)
{
    return add(Scene::load(path));
}

const Scene& SceneManager::add(Scene scene)
{
    for (const std::string& system : scene.systems) {
        if (!_scheduler.hasSceneSystem(system))
            throw std::runtime_error("scene \"" + scene.name + "\": unknown system \"" + system + "\"");
    }
    const std::string name = scene.name;

    _scenes[name] = std::move(scene);
    return _scenes[name];
}

const Scene* SceneManager::find(const std::string& name) const
{
    const auto it = _scenes.find(name);

    return it == _scenes.end() ? nullptr : &it->second;
}

void SceneManager::change(const std::string& name, Registry& registry)
{
    const Scene* next = find(name);

    if (!next)
        throw std::runtime_error("unknown scene \"" + name + "\"");
    if (name == _current)
        return;
    if (const Scene* previous = find(_current)) {
        for (const Listener& listener : _onExit)
            listener(*previous, registry);
    }
    _current = name;
    _scheduler.setSceneSystems(std::unordered_set<std::string>(next->systems.begin(), next->systems.end()));
    for (const Listener& listener : _onEnter)
        listener(*next, registry);
}
