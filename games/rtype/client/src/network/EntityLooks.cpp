/*
** R-Type
** File description:
** EntityLooks
*/

#include "EntityLooks.hpp"
#include <fstream>
#include <nlohmann/json.hpp>
#include <stdexcept>

namespace rtype::client {

    namespace {
        EntityLook readLook(const std::string &name, const nlohmann::json &sprite, const nlohmann::json *body)
        {
            EntityLook look;

            look.name = name;
            look.sheet = sprite.at("sheet").get<std::string>();
            look.x = sprite.at("x").get<float>();
            look.y = sprite.at("y").get<float>();
            look.w = sprite.at("w").get<float>();
            look.h = sprite.at("h").get<float>();
            look.frames = sprite.value("frames", std::size_t{1});
            look.step = sprite.value("step", look.w);
            look.frameTime = sprite.value("frame_time", 0.1f);
            look.rowStep = sprite.value("row_step", 0.f);
            look.rows = sprite.value("rows", std::size_t{1});
            look.scale = sprite.value("scale", 2.f);
            look.fireSound = sprite.value("fire_sound", "");
            look.ship = sprite.value("ship", false);
            look.flipX = sprite.value("flip_x", false);
            look.flipY = sprite.value("flip_y", false);
            look.layer = sprite.value("layer", 1);

            const std::string explosion = sprite.value("explosion", "small");

            if (explosion == "none")
                look.explosion = EntityLook::Explosion::None;
            else if (explosion == "big")
                look.explosion = EntityLook::Explosion::Big;
            else if (explosion != "small")
                throw std::runtime_error("\"explosion\" must be \"none\", \"small\" or \"big\"");
            if (look.sheet.empty() || look.w <= 0.f || look.h <= 0.f || look.frames == 0 || look.rows == 0
                || look.frameTime <= 0.f || look.scale <= 0.f || look.step <= 0.f)
                throw std::runtime_error("empty sheet, or a size, frames, rows, step, frame_time or scale not above 0");
            if (body) {
                look.offsetX = (body->at("w").get<float>() - look.w * look.scale) / 2.f;
                look.offsetY = (body->at("h").get<float>() - look.h * look.scale) / 2.f;
                look.bodyW = body->at("w").get<float>();
                look.bodyH = body->at("h").get<float>();
                look.bodyLayer = body->value("layer", "");
                if (body->contains("hitboxes") && body->at("hitboxes").is_array())
                    for (const nlohmann::json &part : body->at("hitboxes"))
                        look.bodyParts.push_back({part.value("x", 0.f), part.value("y", 0.f), part.value("w", 0.f), part.value("h", 0.f)});
            }
            return look;
        }
    }

    EntityLooks EntityLooks::load(const std::string &path)
    {
        std::ifstream file(path);

        if (!file)
            throw std::runtime_error(path + ": cannot open the entity file");
        EntityLooks looks;
        nlohmann::json root;

        try {
            root = nlohmann::json::parse(file);
            for (const nlohmann::json &entity : root.at("entities")) {
                const std::string name = entity.at("name").get<std::string>();

                if (!entity.contains("sprite")) {
                    looks._looks.emplace_back();
                    continue;
                }
                try {
                    const nlohmann::json *body = nullptr;

                    if (entity.contains("components") && entity["components"].contains("Rigidbody2D"))
                        body = &entity["components"]["Rigidbody2D"];
                    looks._looks.emplace_back(readLook(name, entity["sprite"], body));
                } catch (const std::exception &e) {
                    throw std::runtime_error("entity \"" + name + "\": \"sprite\": " + e.what());
                }
            }
        } catch (const std::exception &e) {
            throw std::runtime_error(path + ": " + e.what());
        }
        return looks;
    }

    const EntityLook *EntityLooks::find(protocol::EntityKind kind) const
    {
        if (kind >= _looks.size() || !_looks[kind])
            return nullptr;
        return &*_looks[kind];
    }

    bool EntityLooks::isShip(protocol::EntityKind kind) const
    {
        const EntityLook *look = find(kind);

        return look && look->ship;
    }

    const EntityLook *EntityLooks::ship() const
    {
        for (const std::optional<EntityLook> &look : _looks)
            if (look && look->ship)
                return &*look;
        return nullptr;
    }
}
