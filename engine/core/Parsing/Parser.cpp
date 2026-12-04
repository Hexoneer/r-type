/*
** R-Type
** File description:
** Parser
*/

#include "Parser.hpp"

#include <algorithm>
#include <fstream>
#include <sstream>
#include <stdexcept>

void Parser::registerComponent(const std::string& name, ComponentBuilder builder)
{
    _builders[name] = std::move(builder);
}

std::unordered_map<std::string, Parser::ComponentBuilder>& Parser::globalBuilders()
{
    static std::unordered_map<std::string, ComponentBuilder> builders;  // safe during static init
    return builders;
}

void Parser::registerGlobal(const std::string& name, ComponentBuilder builder)
{
    globalBuilders()[name] = std::move(builder);
}

std::unordered_map<std::string, Parser::ContextBuilder>& Parser::globalContextBuilders()
{
    static std::unordered_map<std::string, ContextBuilder> builders;
    return builders;
}

void Parser::registerGlobalContext(const std::string& name, ContextBuilder builder)
{
    globalContextBuilders()[name] = std::move(builder);
}

bool Parser::knows(const std::string& name) const
{
    return builder(name) != nullptr || globalContextBuilders().count(name) > 0;
}

void Parser::build(const std::string& name, Registry& registry, EntityHandle entity, const nlohmann::json& data) const
{
    if (const ComponentBuilder* plain = builder(name))
        (*plain)(registry, entity, data);
    else
        globalContextBuilders().at(name)(*this, registry, entity, data);
}

const Parser::ComponentBuilder* Parser::builder(const std::string& name) const
{
    auto it = _builders.find(name);

    if (it != _builders.end())
        return &it->second;
    it = globalBuilders().find(name);
    return it == globalBuilders().end() ? nullptr : &it->second;
}

nlohmann::json Parser::parse(const std::string& text, const std::string& origin) const
{
    nlohmann::json root;

    try {
        root = nlohmann::json::parse(text);
    } catch (const nlohmann::json::parse_error& e) {
        throw std::runtime_error(origin + ": invalid JSON: " + e.what());
    }
    if (!root.is_object() || !root.contains("entities") || !root["entities"].is_array())
        throw std::runtime_error(origin + ": expected an object with an \"entities\" array");
    return root;
}

void Parser::loadString(const std::string& text, const std::string& origin)
{
    const nlohmann::json root = parse(text, origin);
    std::unordered_map<std::string, nlohmann::json> loaded;
    std::vector<std::string> order;

    for (const auto& entity : root["entities"]) {
        if (!entity.is_object() || !entity.contains("name") || !entity["name"].is_string())
            throw std::runtime_error(origin + ": every entity needs a string \"name\"");
        const std::string name = entity["name"];
        const nlohmann::json components = entity.value("components", nlohmann::json::object());

        if (!components.is_object())
            throw std::runtime_error(origin + ": entity \"" + name + "\": \"components\" must be an object");
        for (const auto& [component, data] : components.items()) {
            if (!knows(component))
                throw std::runtime_error(origin + ": entity \"" + name + "\": unknown component \"" + component + "\"");
            if (!data.is_object())
                throw std::runtime_error(origin + ": entity \"" + name + "\": component \"" + component + "\" must be an object");
        }
        if (!loaded.count(name))
            order.push_back(name);
        loaded[name] = components;
    }
    // Only once the whole file is valid: a reloaded name keeps its place.
    for (const std::string& name : order) {
        if (!_entities.count(name))
            _order.push_back(name);
    }
    for (auto& [name, components] : loaded)
        _entities[name] = std::move(components);
    for (auto it = root.begin(); it != root.end(); ++it) {
        if (it.key() != "entities")
            _sections[it.key()] = it.value();
    }
}

const nlohmann::json& Parser::section(const std::string& key) const
{
    static const nlohmann::json none;
    const auto it = _sections.find(key);

    return it == _sections.end() ? none : it->second;
}

void Parser::validate() const
{
    for (const std::string& name : _order) {
        Registry scratch;

        try {
            spawn(name, scratch);
        } catch (const std::exception& e) {
            throw std::runtime_error("entity \"" + name + "\": " + e.what());
        }
    }
}

void Parser::load(const std::string& path)
{
    std::ifstream file(path);
    std::stringstream content;

    if (!file)
        throw std::runtime_error(path + ": cannot open file");
    content << file.rdbuf();
    loadString(content.str(), path);
}

EntityHandle Parser::spawn(const std::string& name, Registry& registry) const
{
    const auto it = _entities.find(name);

    if (it == _entities.end())
        throw std::runtime_error("unknown entity \"" + name + "\"");
    EntityHandle handle = registry.createEntity();

    try {
        for (const auto& [component, data] : it->second.items())
            build(component, registry, handle, data);
    } catch (...) {
        registry.destroyEntity(handle);
        throw;
    }
    return handle;
}

const nlohmann::json& Parser::components(const std::string& name) const
{
    const auto it = _entities.find(name);

    if (it == _entities.end())
        throw std::runtime_error("unknown entity \"" + name + "\"");
    return it->second;
}

std::size_t Parser::index(const std::string& name) const
{
    const auto it = std::find(_order.begin(), _order.end(), name);

    if (it == _order.end())
        throw std::runtime_error("unknown entity \"" + name + "\"");
    return static_cast<std::size_t>(it - _order.begin());
}
