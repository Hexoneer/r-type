/*
** Engine
** File description:
** EcsScripting
*/

#include "EcsScripting.hpp"

#include <pybind11/embed.h>
#include <pybind11/functional.h>
#include <pybind11/stl.h>

#include <algorithm>
#include <optional>
#include <stdexcept>
#include <tuple>
#include <typeindex>

#include "AudioSystem.hpp"
#include "CollisionSystem.hpp"
#include "InputSystem.hpp"
#include "KeyNames.hpp"
#include "Parser.hpp"
#include "PhysicsComponents.hpp"
#include "Rect.hpp"
#include "Rigidbody2D.hpp"
#include "Script.hpp"
#include "ScriptSystem.hpp"
#include "Sprite.hpp"
#include "Text.hpp"
#include "Transform2D.hpp"
#include "Velocity.hpp"

namespace py = pybind11;
using json = nlohmann::json;

namespace ecs_scripting {
    namespace {
        Context g_context;
        std::map<std::string, ActionId> g_actions;

        Registry& world() { return ScriptSystem::registry(); }

        // ---- JSON <-> Python (the fields of the declared components) -------------------------------
        py::object toPython(const json& j)
        {
            switch (j.type()) {
            case json::value_t::null: return py::none();
            case json::value_t::boolean: return py::bool_(j.get<bool>());
            case json::value_t::number_integer: return py::int_(j.get<long long>());
            case json::value_t::number_unsigned: return py::int_(j.get<unsigned long long>());
            case json::value_t::number_float: return py::float_(j.get<double>());
            case json::value_t::string: return py::str(j.get<std::string>());
            case json::value_t::array: {
                py::list list;
                for (const json& item : j)
                    list.append(toPython(item));
                return list;
            }
            default: {
                py::dict dict;
                for (auto it = j.begin(); it != j.end(); ++it)
                    dict[py::str(it.key())] = toPython(it.value());
                return dict;
            }
            }
        }

        json fromPython(const py::handle& o)
        {
            if (o.is_none())
                return nullptr;
            if (py::isinstance<py::bool_>(o))
                return o.cast<bool>();   // before int: a bool is an int in Python
            if (py::isinstance<py::int_>(o))
                return o.cast<long long>();
            if (py::isinstance<py::float_>(o))
                return o.cast<double>();
            if (py::isinstance<py::str>(o))
                return o.cast<std::string>();
            if (py::isinstance<py::dict>(o)) {
                json object = json::object();
                for (auto item : o.cast<py::dict>())
                    object[py::str(item.first).cast<std::string>()] = fromPython(item.second);
                return object;
            }
            if (py::isinstance<py::list>(o) || py::isinstance<py::tuple>(o)) {
                json array = json::array();
                for (auto item : o)
                    array.push_back(fromPython(item));
                return array;
            }
            throw std::runtime_error("a component field is a number, a string, a bool, None, a list or a dict");
        }

        // ---- JSON components ------------------------------------------------------------------------------
        template <class C>
        void color(C& c, const json& j)
        {
            if (!j.contains("color"))
                return;
            const json& rgba = j["color"];

            if (!rgba.is_array() || rgba.size() < 3 || rgba.size() > 4)
                throw std::runtime_error("\"color\" is [r, g, b] or [r, g, b, a]");
            c.r = rgba[0].get<uint8_t>();
            c.g = rgba[1].get<uint8_t>();
            c.b = rgba[2].get<uint8_t>();
            c.a = rgba.size() == 4 ? rgba[3].get<uint8_t>() : 255;
        }

        void registerComponents()
        {
            using parsing::field;

            Parser::defineFields<Transform2D>("Transform2D", field("x", &Transform2D::x, 0.f), field("y", &Transform2D::y, 0.f),
                                              field("scale_x", &Transform2D::scaleX, 1.f), field("scale_y", &Transform2D::scaleY, 1.f));
            physics::registerComponents();   // Rigidbody2D and Velocity, with the layers of the entity file
            Parser::registerGlobal("Rect", [](Registry& r, EntityHandle h, const json& j) {
                Rect* rect = r.emplaceComponent<Rect>(h, j.at("width").get<float>(), j.at("height").get<float>(), j.value("layer", 0));

                color(*rect, j);
            });
            Parser::registerGlobal("Sprite", [](Registry& r, EntityHandle h, const json& j) {
                Sprite* sprite = r.emplaceComponent<Sprite>(h, j.at("url").get<std::string>());

                if (j.contains("source")) {   // [x, y, w, h] in the texture
                    const json& s = j["source"];

                    if (!s.is_array() || s.size() != 4)
                        throw std::runtime_error("\"source\" is [x, y, w, h]");
                    sprite->srcX = s[0].get<float>();
                    sprite->srcY = s[1].get<float>();
                    sprite->srcW = s[2].get<float>();
                    sprite->srcH = s[3].get<float>();
                }
                sprite->layer = j.value("layer", 0);
                sprite->flipX = j.value("flip_x", false);
                color(*sprite, j);
            });
            Parser::registerGlobal("Text", [](Registry& r, EntityHandle h, const json& j) {
                Text* text = r.emplaceComponent<Text>(h, j.value("text", std::string()), j.value("size", 20), j.value("layer", 0));
                const std::string align = j.value("align", "left");

                if (align != "left" && align != "center")
                    throw std::runtime_error("\"align\" is \"left\" or \"center\"");
                text->align = align == "center" ? Text::Align::Center : Text::Align::Left;
                text->font = j.value("font", std::string());
                color(*text, j);
            });
            Parser::registerGlobal("Script", [](Registry& r, EntityHandle h, const json& j) {
                r.emplaceComponent<Script>(h, j.at("module").get<std::string>(), j.value("group", std::string()));
            });
        }

        // Name of a collision layer number, from the "layers" of the entity file; the number itself if it has none.
        std::string layerName(int layer)
        {
            try {
                if (!g_context.parser)
                    return std::to_string(layer);
                const std::vector<std::string> names = physics::layerNames(*g_context.parser);

                if (layer >= 0 && layer < static_cast<int>(names.size()))
                    return names[layer];
            } catch (const std::exception&) {
            }
            return std::to_string(layer);
        }

        ActionId action(const std::string& name)
        {
            const auto it = g_actions.find(name);

            if (it == g_actions.end())
                throw std::runtime_error("unknown action \"" + name + "\" (not in the controls of the game)");
            return it->second;
        }

        InputSystem& input()
        {
            if (!g_context.input)
                throw std::runtime_error("this game has no input");
            return *g_context.input;
        }

        // ---- declared components -----------------------------------------------------------------------
        const std::map<std::string, std::type_index>& engineComponents()
        {
            static const std::map<std::string, std::type_index> table{
                {"Transform2D", typeid(Transform2D)}, {"Rect", typeid(Rect)}, {"Sprite", typeid(Sprite)},
                {"Text", typeid(Text)}, {"Rigidbody2D", typeid(Rigidbody2D)}, {"Velocity", typeid(Velocity)},
                {"Script", typeid(Script)}};

            return table;
        }

        // The value of a declared component: its defaults, with the fields of @p given over them.
        json declaredValue(const std::string& name, const json& given)
        {
            const json& defaults = g_context.components.at(name);
            json value = defaults;

            if (given.is_null())
                return value;
            if (!given.is_object())
                throw std::runtime_error("component \"" + name + "\": expected an object of fields");
            for (auto it = given.begin(); it != given.end(); ++it) {
                if (!defaults.contains(it.key()))
                    throw std::runtime_error("component \"" + name + "\": unknown field \"" + it.key() + "\"");
                value[it.key()] = it.value();
            }
            return value;
        }

        void registerDeclared()
        {
            for (const auto& [name, defaults] : g_context.components) {
                if (engineComponents().count(name))
                    throw std::runtime_error("component \"" + name + "\" is an engine component: pick another name");
                if (!defaults.is_object())
                    throw std::runtime_error("component \"" + name + "\": the defaults are an object (empty for a tag)");
                Parser::registerGlobal(name, [name](Registry& r, EntityHandle h, const json& j) {
                    DynamicComponents* dc = r.getComponent<DynamicComponents>(h);

                    if (!dc)
                        dc = r.emplaceComponent<DynamicComponents>(h);
                    dc->data[name] = declaredValue(name, j);
                });
            }
        }

        // A declared component of an entity as Python sees it: found again at each access, so it never dangles.
        class ComponentRef {
        public:
            EntityHandle entity;
            std::string name;
        };

        json& slot(const ComponentRef& ref)
        {
            DynamicComponents* dc = world().getComponent<DynamicComponents>(ref.entity);

            if (!dc || !dc->data.count(ref.name))
                throw py::value_error("the entity is gone or no longer has \"" + ref.name + "\"");
            return dc->data[ref.name];
        }

        void checkField(const ComponentRef& ref, const std::string& key)
        {
            if (!g_context.components.at(ref.name).contains(key))
                throw py::attribute_error("component \"" + ref.name + "\" has no field \"" + key + "\"");
        }
    }

    void install(Context context)
    {
        g_context = std::move(context);
        registerComponents();
        registerDeclared();
        // The keys of each action, bound once: ActionId is the position of the name in the controls.
        if (g_context.input) {
            ActionId id = 0;

            for (const auto& [name, keys] : g_context.controls) {
                g_actions[name] = id;
                for (const std::string& key : keys) {
                    const auto parsed = keyFromName(key);

                    if (!parsed)
                        throw std::runtime_error("controls \"" + name + "\": unknown key \"" + key + "\"");
                    g_context.input->bind(id, *parsed);
                }
                ++id;
            }
        }
    }

    void BodySyncSystem::update(Registry& registry, Clock::Duration)
    {
        registry.each<Transform2D, Rigidbody2D>([](EntityHandle, Transform2D& t, Rigidbody2D& b) { b.setPosition(t.x, t.y); });
    }
}

using namespace ecs_scripting;

PYBIND11_EMBEDDED_MODULE(ecs, m)
{
    py::module_::import("engine");   // registers the Entity type

    py::class_<Transform2D>(m, "Transform")
        .def_readwrite("x", &Transform2D::x)
        .def_readwrite("y", &Transform2D::y)
        .def_readwrite("scale_x", &Transform2D::scaleX)
        .def_readwrite("scale_y", &Transform2D::scaleY);
    py::class_<Rect>(m, "Rect")
        .def_readwrite("width", &Rect::width)
        .def_readwrite("height", &Rect::height)
        .def_readwrite("layer", &Rect::layer)
        .def_readwrite("r", &Rect::r).def_readwrite("g", &Rect::g).def_readwrite("b", &Rect::b).def_readwrite("a", &Rect::a);
    py::class_<Sprite>(m, "Sprite")
        .def_property("url", [](const Sprite& s) { return s.url; }, [](Sprite& s, const std::string& url) { s.url = url; s.texture = 0; })
        .def_readwrite("src_x", &Sprite::srcX).def_readwrite("src_y", &Sprite::srcY)
        .def_readwrite("src_w", &Sprite::srcW).def_readwrite("src_h", &Sprite::srcH)
        .def_readwrite("layer", &Sprite::layer)
        .def_readwrite("flip_x", &Sprite::flipX)
        .def_readwrite("r", &Sprite::r).def_readwrite("g", &Sprite::g).def_readwrite("b", &Sprite::b).def_readwrite("a", &Sprite::a);
    py::class_<Text>(m, "Text")
        .def_readwrite("text", &Text::text)
        .def_readwrite("size", &Text::size)
        .def_readwrite("layer", &Text::layer)
        .def_readwrite("r", &Text::r).def_readwrite("g", &Text::g).def_readwrite("b", &Text::b).def_readwrite("a", &Text::a);
    py::class_<Rigidbody2D>(m, "Body")
        .def_property("x", [](Rigidbody2D& b) { return b.box.x; }, [](Rigidbody2D& b, float v) { b.box.x = v; })
        .def_property("y", [](Rigidbody2D& b) { return b.box.y; }, [](Rigidbody2D& b, float v) { b.box.y = v; })
        .def_property("w", [](Rigidbody2D& b) { return b.box.w; }, [](Rigidbody2D& b, float v) { b.box.w = v; })
        .def_property("h", [](Rigidbody2D& b) { return b.box.h; }, [](Rigidbody2D& b, float v) { b.box.h = v; })
        .def_property_readonly("layer", [](Rigidbody2D& b) { return layerName(b.layer); });

    const auto component = [&m](const char* name, auto getter) {
        m.def(name, [getter](EntityHandle e) { return getter(world(), e); }, py::return_value_policy::reference);
    };
    component("transform", [](Registry& r, EntityHandle e) { return r.getComponent<Transform2D>(e); });
    component("rect", [](Registry& r, EntityHandle e) { return r.getComponent<Rect>(e); });
    component("sprite", [](Registry& r, EntityHandle e) { return r.getComponent<Sprite>(e); });
    component("text", [](Registry& r, EntityHandle e) { return r.getComponent<Text>(e); });
    component("body", [](Registry& r, EntityHandle e) { return r.getComponent<Rigidbody2D>(e); });

    m.def("spawn", [](const std::string& name, std::optional<float> x, std::optional<float> y) {
        if (!g_context.parser)
            throw std::runtime_error("this game has no entity templates");
        const EntityHandle e = g_context.parser->spawn(name, world());

        if (Transform2D* t = world().getComponent<Transform2D>(e)) {
            if (x) t->x = *x;
            if (y) t->y = *y;
        }
        if (Rigidbody2D* b = world().getComponent<Rigidbody2D>(e)) {
            if (Transform2D* t = world().getComponent<Transform2D>(e))
                b->setPosition(t->x, t->y);   // in place for this tick's collisions
        }
        return e;
    }, py::arg("template"), py::arg("x") = std::nullopt, py::arg("y") = std::nullopt);
    py::class_<ComponentRef>(m, "Component")
        .def("__getattr__", [](const ComponentRef& r, const std::string& key) {
            checkField(r, key);
            return toPython(slot(r).at(key));
        })
        .def("__setattr__", [](const ComponentRef& r, const std::string& key, const py::object& value) {
            checkField(r, key);
            slot(r)[key] = fromPython(value);
        })
        .def("__getitem__", [](const ComponentRef& r, const std::string& key) {
            checkField(r, key);
            return toPython(slot(r).at(key));
        })
        .def("__setitem__", [](const ComponentRef& r, const std::string& key, const py::object& value) {
            checkField(r, key);
            slot(r)[key] = fromPython(value);
        })
        .def("__contains__", [](const ComponentRef& r, const std::string& key) { return slot(r).contains(key); })
        .def("to_dict", [](const ComponentRef& r) { return toPython(slot(r)); })
        .def("__repr__", [](const ComponentRef& r) { return r.name + slot(r).dump(); });

    m.def("query", [](const py::args& names) {
        if (names.empty())
            throw std::runtime_error("query() needs at least one component");
        std::vector<std::type_index> types;
        std::vector<std::string> declared;

        for (const py::handle& item : names) {
            const std::string name = py::cast<std::string>(item);
            const auto engine = engineComponents().find(name);

            if (engine != engineComponents().end())
                types.push_back(engine->second);
            else if (g_context.components.count(name))
                declared.push_back(name);
            else
                throw std::runtime_error("unknown component \"" + name + "\"");
        }
        std::vector<EntityHandle> found;
        const std::vector<EntityHandle> base = types.empty() ? world().getEntitiesWith({typeid(DynamicComponents)})
                                                             : world().getEntitiesWith({types.front()});

        for (EntityHandle h : base) {
            bool all = true;

            for (std::size_t i = 1; all && i < types.size(); ++i)
                all = world().getComponent(h, types[i]) != nullptr;
            if (all && !declared.empty()) {
                const DynamicComponents* dc = world().getComponent<DynamicComponents>(h);

                for (const std::string& name : declared)
                    all = all && dc && dc->data.count(name);
            }
            if (all)
                found.push_back(h);
        }
        return found;
    });
    m.def("has", [](EntityHandle e, const std::string& name) {
        const auto engine = engineComponents().find(name);

        if (engine != engineComponents().end())
            return world().getComponent(e, engine->second) != nullptr;
        const DynamicComponents* dc = world().getComponent<DynamicComponents>(e);

        return dc && dc->data.count(name) > 0;
    });
    m.def("get", [](EntityHandle e, const std::string& name) -> py::object {
        const auto reference = py::return_value_policy::reference;

        if (name == "Transform2D") return py::cast(world().getComponent<Transform2D>(e), reference);
        if (name == "Rect") return py::cast(world().getComponent<Rect>(e), reference);
        if (name == "Sprite") return py::cast(world().getComponent<Sprite>(e), reference);
        if (name == "Text") return py::cast(world().getComponent<Text>(e), reference);
        if (name == "Rigidbody2D") return py::cast(world().getComponent<Rigidbody2D>(e), reference);
        if (!g_context.components.count(name))
            throw std::runtime_error("unknown component \"" + name + "\"");
        const DynamicComponents* dc = world().getComponent<DynamicComponents>(e);

        if (!dc || !dc->data.count(name))
            return py::none();
        return py::cast(ComponentRef{e, name});
    });
    m.def("add", [](EntityHandle e, const std::string& name, const py::kwargs& fields) {
        if (!g_context.components.count(name))
            throw std::runtime_error("\"" + name + "\" is not a declared component (only those can be added)");
        DynamicComponents* dc = world().getComponent<DynamicComponents>(e);

        if (!dc)
            dc = world().emplaceComponent<DynamicComponents>(e);
        if (!dc)
            throw std::runtime_error("the entity is gone");
        dc->data[name] = declaredValue(name, fromPython(fields));
        return ComponentRef{e, name};
    });
    m.def("remove", [](EntityHandle e, const std::string& name) {
        if (DynamicComponents* dc = world().getComponent<DynamicComponents>(e))
            dc->data.erase(name);
    });

    m.def("down", [](const std::string& name) { return input().isActionDown(action(name)); });
    m.def("pressed", [](const std::string& name) { return input().isActionPressed(action(name)); });
    m.def("released", [](const std::string& name) { return input().isActionReleased(action(name)); });

    m.def("collisions", [] {
        if (!g_context.collisions)
            throw std::runtime_error("this game has no collisions");
        const auto name = [](int layer) { return layerName(layer); };
        std::vector<std::tuple<EntityHandle, EntityHandle, std::string, std::string>> out;

        for (const CollisionEvent& ev : g_context.collisions->collisions())
            out.emplace_back(ev.a, ev.b, name(ev.layerA), name(ev.layerB));
        return out;
    });
    m.def("play", [](const std::string& sound, float volume) {
        if (g_context.audio)
            g_context.audio->play(sound, volume);
    }, py::arg("sound"), py::arg("volume") = 1.0f);
    m.def("stop", [](const std::string& sound) {
        if (g_context.audio)
            g_context.audio->stop(sound);
    }, py::arg("sound"));
    m.def("play_music", [](const std::string& music, bool loop) {
        if (g_context.audio)
            g_context.audio->playMusic(music, loop);
    }, py::arg("music"), py::arg("loop") = true);
    m.def("quit", [] {
        if (g_context.quit)
            g_context.quit();
    });
    m.attr("WIDTH") = g_context.width;
    m.attr("HEIGHT") = g_context.height;
}
