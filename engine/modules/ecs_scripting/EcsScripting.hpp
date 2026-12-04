/*
** Engine
** File description:
** EcsScripting
*/

#pragma once

#include <functional>
#include <map>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>
#include "ecs/IComponents.hpp"
#include "system/ISystem.hpp"

class AudioSystem;
class CollisionSystem;
class InputSystem;
class Parser;

/**
 * @brief Makes a whole game writable as JSON and Python, with no C++ of its own.
 *
 * Two things: the names under which components can be used in the JSON entity files, and the Python
 * module `ecs` that reaches them from the scripts of a ScriptSystem.
 *
 * Components are of two kinds:
 *  - the ones of the engine, with a fixed shape: Transform2D, Rect, Sprite, Text, Script, and Rigidbody2D and
 *    Velocity (see physics/PhysicsComponents.hpp: the layers are those of the entity file);
 *  - the ones the game declares (Context::components): a name and the default value of each field, as JSON.
 *    They hold the data of the game (a Jumper with its gravity, a Platform with its bounce...); an empty one
 *    is a tag. An entity template uses them like the others, overriding the fields it wants:
 *    `"Jumper": { "jump_speed": 950 }`. A field that is not declared is an error, so a typo is found at start.
 *
 * @code
 * ecs_scripting::Context context;
 * context.parser = &parser; context.input = &input; context.components = {{"Jumper", {{"gravity", 1800}}}};
 * ecs_scripting::install(context);   // before parser.load() and before the first ScriptSystem update
 * @endcode
 *
 * Python side, the module `ecs`:
 *  - query(*components) -> [Entity]: the entities that have all of them (engine or declared ones, by name);
 *    has(e, name); get(e, name) -> the component, or None; add(e, name, **fields); remove(e, name) (declared ones)
 *  - a declared component read with get() is read and written with attributes: `jumper.gravity += 10`; it
 *    stays valid, it looks the entity up at each access (and raises if the entity is gone)
 *  - spawn(template, x=None, y=None) -> Entity
 *  - transform(e), rect(e), sprite(e), text(e), body(e): the engine components, or None. Like every component
 *    of the engine handed to Python they are only valid until the next spawn / destroy: use them at once.
 *  - down(action), pressed(action), released(action): the actions of Context::controls
 *  - collisions() -> [(a, b, layer_a, layer_b)] of the last Physics phase (CollisionSystem)
 *  - play(sound, volume=1.0), stop(sound), play_music(name, loop=True), quit(), WIDTH, HEIGHT
 */
namespace ecs_scripting {

    /// @brief The declared components of an entity: name -> its fields (a JSON object).
    class DynamicComponents : public IComponents {
    public:
        ~DynamicComponents() override = default;
        std::map<std::string, nlohmann::json> data; ///< Component name -> value.
    };

    /// @brief What the Python module needs from the game; every pointer is optional (null: the matching functions raise).
    class Context {
    public:
        Parser* parser = nullptr;                  ///< Where ecs.spawn() finds its templates.
        InputSystem* input = nullptr;              ///< Reads the actions of @c controls.
        AudioSystem* audio = nullptr;              ///< ecs.play(), ecs.play_music().
        CollisionSystem* collisions = nullptr;     ///< ecs.collisions().
        std::map<std::string, std::vector<std::string>> controls; ///< Action name -> key names ("LEFT", "A"...), bound at install().
        std::map<std::string, nlohmann::json> components;         ///< Declared components: name -> default fields (an object).
        float width = 0.f;                         ///< ecs.WIDTH.
        float height = 0.f;                        ///< ecs.HEIGHT.
        std::function<void()> quit;                ///< ecs.quit().
    };

    /// @brief Registers the JSON components and gives the context to the Python module. Call once.
    /// @param context What the module needs; copied.
    /// @throws std::runtime_error A declared component named like an engine one, or not an object, or an unknown key.
    void install(Context context);

    /// @brief Copies the Transform2D position to the Rigidbody2D box of every entity that has both.
    ///
    /// The scripts move the Transform2D (what is drawn); run this before the CollisionSystem.
    class BodySyncSystem : public ISystem {
    public:
        void update(Registry& registry, Clock::Duration dt) override;
    };
}
