/*
** Engine
** File description:
** PhysicsComponents
*/

#include "PhysicsComponents.hpp"

#include <algorithm>
#include <stdexcept>

#include "CollisionSystem.hpp"
#include "Parser.hpp"
#include "Rigidbody2D.hpp"
#include "Velocity.hpp"

namespace physics {

    void registerComponents()
    {
        using parsing::field;
        using json = nlohmann::json;

        Parser::defineFields<Velocity>("Velocity", field("speed", &Velocity::speed), field("gravity", &Velocity::gravity),
                                       field("acceleration", &Velocity::acceleration), field("slow", &Velocity::slow));
        Parser::registerGlobalContext("Rigidbody2D", [](const Parser& parser, Registry& r, EntityHandle h, const json& j) {
            const float w = j.at("w").get<float>();
            const float h2 = j.at("h").get<float>();
            Rigidbody2D* body = r.emplaceComponent<Rigidbody2D>(h, AABB{0.f, 0.f, w, h2}, layerIndex(parser, j.at("layer").get<std::string>()));

            for (const json& part : j.value("hitboxes", json::array())) {
                const AABB box{part.at("x").get<float>(), part.at("y").get<float>(), part.at("w").get<float>(), part.at("h").get<float>()};

                if (box.w <= 0.f || box.h <= 0.f || box.x < 0.f || box.y < 0.f || box.x + box.w > w || box.y + box.h > h2)
                    throw std::runtime_error("every \"hitboxes\" entry is {x, y, w, h} inside the w x h box");
                body->parts.push_back(box);
            }
        });
    }

    std::vector<std::string> layerNames(const Parser& parser)
    {
        const nlohmann::json& layers = parser.section("layers");

        if (!layers.is_array() || layers.empty())
            throw std::runtime_error("the file needs a \"layers\" list of names");
        std::vector<std::string> names;

        for (const nlohmann::json& name : layers) {
            if (!name.is_string() || name.get<std::string>().empty())
                throw std::runtime_error("\"layers\": every layer is a name");
            if (std::find(names.begin(), names.end(), name.get<std::string>()) != names.end())
                throw std::runtime_error("layer \"" + name.get<std::string>() + "\" declared twice");
            names.push_back(name.get<std::string>());
        }
        return names;
    }

    int layerIndex(const Parser& parser, const std::string& name)
    {
        const std::vector<std::string> names = layerNames(parser);
        const auto it = std::find(names.begin(), names.end(), name);

        if (it == names.end())
            throw std::runtime_error("unknown layer \"" + name + "\"");
        return static_cast<int>(it - names.begin());
    }

    void allowCollisions(CollisionSystem& collisions, const Parser& parser)
    {
        for (const nlohmann::json& pair : parser.section("collisions")) {
            if (!pair.is_array() || pair.size() != 2 || !pair[0].is_string() || !pair[1].is_string())
                throw std::runtime_error("\"collisions\": every entry is a pair of layer names");
            collisions.allow(layerIndex(parser, pair[0]), layerIndex(parser, pair[1]));
        }
    }

    void loadEntities(Parser& parser, const std::string& path)
    {
        registerComponents();
        parser.load(path);
        // The layers are checked when the file declares them; a body that names one needs them (validate() below).
        if (!parser.section("layers").is_null() || !parser.section("collisions").is_null()) {
            layerNames(parser);
            CollisionSystem scratch;

            try {
                allowCollisions(scratch, parser);
            } catch (const std::exception& e) {
                throw std::runtime_error(path + ": " + e.what());
            }
        }
        try {
            parser.validate();
        } catch (const std::exception& e) {
            throw std::runtime_error(path + ": " + e.what());
        }
    }
}
