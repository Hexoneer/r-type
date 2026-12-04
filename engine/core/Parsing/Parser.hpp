/*
** R-Type
** File description:
** Parser
*/

#pragma once
#include <functional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "ecs/Registry.hpp"

/**
 * @brief Builds entities from JSON templates.
 *
 * The engine does not know the game components: the game registers, for each
 * component name used in the JSON, a builder that reads its fields and attaches
 * it to the entity. A file looks like:
 *
 * @code
 * {
 *   "entities": [
 *     { "name": "TrashMob",
 *       "components": {
 *         "Velocity":    { "speed": 120 },
 *         "Life":        { "hp": 3 },
 *         "Rigidbody2D": { "x": 0, "y": 0, "w": 33, "h": 36, "layer": 2 }
 *       } }
 *   ]
 * }
 * @endcode
 *
 * @code
 * Parser parser;
 * parser.registerComponent("Life", [](Registry& r, EntityHandle h, const nlohmann::json& j) {
 *     r.emplaceComponent<Life>(h, j.value("hp", 1));
 * });
 * parser.load("assets/entities.json");
 * EntityHandle mob = parser.spawn("TrashMob", registry);
 * @endcode
 *
 * Every error (unreadable file, invalid JSON, unknown component or entity) is
 * reported with a std::runtime_error whose message names the culprit.
 */
namespace parsing {
    /// JSON key read as a constructor argument; the key must be present.
    template <class T>
    class Required {
    public:
        const char* key; ///< Name of the JSON key.
    };

    /// JSON key read as a constructor argument; @c fallback is used when it is absent.
    template <class T>
    class Optional {
    public:
        const char* key; ///< Name of the JSON key.
        T fallback;      ///< Value used when the key is absent.
    };

    /// JSON key stored in the member @c member of a default-constructed component.
    template <class C, class T>
    class Field {
    public:
        const char* key; ///< Name of the JSON key.
        T C::* member;   ///< Member of the component that receives the value.
        T fallback;      ///< Value used when the key is absent.
    };

    /// @brief Names a JSON key that must be present.
    /// @param key Name of the key.
    /// @return The argument description, to pass to Parser::component().
    template <class T>
    Required<T> required(const char* key) { return {key}; }

    /// @brief Names a JSON key that may be absent.
    /// @param key Name of the key.
    /// @param fallback Value used when the key is absent.
    /// @return The argument description, to pass to Parser::component().
    template <class T>
    Optional<T> optional(const char* key, T fallback) { return {key, fallback}; }

    /// @brief Names a JSON key stored in a member of the component.
    /// @param key Name of the key.
    /// @param member Member of the component that receives the value.
    /// @param fallback Value used when the key is absent.
    /// @return The field description, to pass to Parser::fields().
    template <class C, class T>
    Field<C, T> field(const char* key, T C::* member, T fallback = T{}) { return {key, member, fallback}; }

    /// @brief Reads a required key.
    /// @param j JSON object of the component.
    /// @param arg Key to read.
    /// @return The value of the key.
    /// @throws nlohmann::json::exception If the key is absent or has a wrong type.
    template <class T>
    T read(const nlohmann::json& j, const Required<T>& arg) { return j.at(arg.key).template get<T>(); }

    /// @brief Reads an optional key.
    /// @param j JSON object of the component.
    /// @param arg Key to read.
    /// @return The value of the key, or its fallback when it is absent.
    template <class T>
    T read(const nlohmann::json& j, const Optional<T>& arg) { return j.value(arg.key, arg.fallback); }
}

/**
 * @brief Loads entity templates from JSON files and spawns entities from them.
 *
 * See the namespace parsing for the JSON format and an example.
 */
class Parser {
public:
    /// Reads the fields of @p data and attaches the component to @p entity.
    using ComponentBuilder = std::function<void(Registry&, EntityHandle, const nlohmann::json&)>;

    /// Same, for a component that needs the file it comes from (its other top-level sections, see section()).
    using ContextBuilder = std::function<void(const Parser&, Registry&, EntityHandle, const nlohmann::json&)>;

    Parser() = default;
    ~Parser() = default;

    /**
     * @brief Registers the builder used for the component called @p name in the JSON.
     *
     * @param name Component name as written in the JSON files.
     * @param builder Function attaching the component; replaces a previous one of the same name.
     */
    void registerComponent(const std::string& name, ComponentBuilder builder);

    /**
     * @brief Registers a builder for every Parser (prefab loaders included).
     *
     * Meant to be called once per component, next to the component, from a
     * static initializer: the code loading the prefabs then never names a
     * component. A builder registered on one Parser with registerComponent()
     * takes precedence over the global one.
     *
     * @param name Component name as written in the JSON files.
     * @param builder Function attaching the component.
     */
    static void registerGlobal(const std::string& name, ComponentBuilder builder);

    /**
     * @brief Registers for every Parser a builder that reads the file it was loaded from.
     *
     * A Rigidbody2D names its collision layer, a number given by the "layers" section of the same file: its
     * builder asks the parser for it with section().
     *
     * @param name Component name as written in the JSON files.
     * @param builder Function attaching the component.
     */
    static void registerGlobalContext(const std::string& name, ContextBuilder builder);

    /**
     * @brief Global counterpart of component().
     *
     * @param name Component name as written in the JSON files.
     * @param args JSON keys read as constructor arguments, in order.
     * @return Always true, so the call can initialize a static.
     */
    template <class C, class... Args>
    static bool define(const std::string& name, Args... args)
    {
        registerGlobal(name, [=](Registry& r, EntityHandle h, const nlohmann::json& j) {
            r.emplaceComponent<C>(h, parsing::read(j, args)...);
        });
        return true;
    }

    /**
     * @brief Global counterpart of fields().
     *
     * @param name Component name as written in the JSON files.
     * @param fields JSON keys stored in members of the component.
     * @return Always true, so the call can initialize a static.
     */
    template <class C, class... Fields>
    static bool defineFields(const std::string& name, Fields... fields)
    {
        registerGlobal(name, [=](Registry& r, EntityHandle h, const nlohmann::json& j) {
            C* c = r.emplaceComponent<C>(h);
            ((c->*fields.member = j.value(fields.key, fields.fallback)), ...);
        });
        return true;
    }

    /**
     * @brief Registers a component built by its constructor, one line per component.
     *
     * Each argument names a JSON key (parsing::required / parsing::optional),
     * in the order of the constructor parameters.
     *
     * @code
     * parser.component<Life>("Life", parsing::required<int>("hp"));
     * parser.component<Gun>("Gun", parsing::optional("cooldown", 1.f), parsing::optional("min", 1.5f));
     * @endcode
     *
     * @param name Component name as written in the JSON files.
     * @param args JSON keys read as constructor arguments, in order.
     */
    template <class C, class... Args>
    void component(const std::string& name, Args... args)
    {
        registerComponent(name, [=](Registry& r, EntityHandle h, const nlohmann::json& j) {
            r.emplaceComponent<C>(h, parsing::read(j, args)...);
        });
    }

    /**
     * @brief Registers a default-constructible component filled field by field.
     *
     * @code
     * parser.fields<Velocity>("Velocity", parsing::field("speed", &Velocity::speed));
     * @endcode
     *
     * @param name Component name as written in the JSON files.
     * @param fields JSON keys stored in members of the component.
     */
    template <class C, class... Fields>
    void fields(const std::string& name, Fields... fields)
    {
        registerComponent(name, [=](Registry& r, EntityHandle h, const nlohmann::json& j) {
            C* c = r.emplaceComponent<C>(h);
            ((c->*fields.member = j.value(fields.key, fields.fallback)), ...);
        });
    }

    /**
     * @brief Loads the entity templates of a JSON file.
     *
     * The file is fully validated before anything is stored: on error no
     * template of this file is added. A template with an already known name
     * replaces the old one.
     *
     * @param path Path of the JSON file.
     * @throws std::runtime_error If the file cannot be read, is not valid JSON,
     * has a wrong structure or uses a component that was not registered.
     */
    void load(const std::string& path);

    /**
     * @brief A top-level section of the loaded file other than "entities" (for example "layers").
     *
     * @param key Name of the section.
     * @return Its JSON, or null when no loaded file had it. A later file replaces a section of the same name.
     */
    const nlohmann::json& section(const std::string& key) const;

    /**
     * @brief Builds every template once in a scratch world, to find the errors of a file at start.
     *
     * A component that fails (a missing field, an unknown layer...) is reported with the name of the entity,
     * instead of making a spawn fail in the middle of a game.
     *
     * @throws std::runtime_error Naming the entity and the problem.
     */
    void validate() const;

    /**
     * @brief Same as load() for JSON text already in memory.
     *
     * @param text JSON content.
     * @param origin Name shown in error messages (file name, "<memory>"...).
     */
    void loadString(const std::string& text, const std::string& origin = "<memory>");

    /**
     * @brief Creates an entity from a loaded template.
     *
     * @param name Template name ("name" field in the JSON).
     * @param registry Registry that receives the entity.
     * @return Handle of the new entity.
     * @throws std::runtime_error If no template has this name.
     */
    EntityHandle spawn(const std::string& name, Registry& registry) const;

    /**
     * @brief "components" object of a loaded template.
     *
     * @param name Template name.
     * @return The JSON object listing the components of the template.
     * @throws std::runtime_error If no template has this name.
     */
    const nlohmann::json& components(const std::string& name) const;

    /// @brief Tells whether a template is known.
    /// @param name Template name.
    /// @return true if a template called @p name was loaded.
    bool has(const std::string& name) const { return _entities.count(name) != 0; }

    /// @brief Names of the loaded templates.
    /// @return Names of the loaded templates, in the order they were first loaded (file order).
    std::vector<std::string> names() const { return _order; }

    /**
     * @brief Position of a template in names(): a number that names it, the same for
     * everyone who reads the same files (a network id of the entity kind, for example).
     *
     * @param name Template name.
     * @return Index of the template in names().
     * @throws std::runtime_error If no template has this name.
     */
    std::size_t index(const std::string& name) const;

private:
    static std::unordered_map<std::string, ComponentBuilder>& globalBuilders();
    const ComponentBuilder* builder(const std::string& name) const;
    static std::unordered_map<std::string, ContextBuilder>& globalContextBuilders();
    bool knows(const std::string& name) const;
    void build(const std::string& name, Registry& registry, EntityHandle entity, const nlohmann::json& data) const;

    nlohmann::json parse(const std::string& text, const std::string& origin) const;

    std::unordered_map<std::string, ComponentBuilder> _builders;
    std::unordered_map<std::string,
     nlohmann::json> _entities;  ///< name -> "components" object
    std::vector<std::string> _order;   ///< names, in the order they were first loaded
    std::unordered_map<std::string, nlohmann::json> _sections;   ///< top-level keys other than "entities"
};

