/*
** R-Type
** File description:
** Visuals
*/

#include "Visuals.hpp"
#include <fstream>
#include <nlohmann/json.hpp>
#include <stdexcept>

namespace rtype::client {

    namespace {
        Color readColor(const nlohmann::json &colors, const char *name, Color fallback)
        {
            if (!colors.contains(name))
                return fallback;
            const std::vector<int> rgb = colors.at(name).get<std::vector<int>>();

            if (rgb.size() != 3)
                throw std::runtime_error(std::string("\"colors\": \"") + name + "\" must be [r, g, b]");
            for (int c : rgb)
                if (c < 0 || c > 255)
                    throw std::runtime_error(std::string("\"colors\": \"") + name + "\": values from 0 to 255");
            return {static_cast<uint8_t>(rgb[0]), static_cast<uint8_t>(rgb[1]), static_cast<uint8_t>(rgb[2])};
        }

        void readHud(const nlohmann::json &json, HudVisual &hud)
        {
            hud.shipScale = json.value("ship_scale", hud.shipScale);
            hud.barX = json.value("x", hud.barX);
            hud.barY = json.value("y", hud.barY);
            hud.blockMargin = json.value("block_margin", hud.blockMargin);
            hud.livesX = json.value("lives_x", hud.livesX);
            hud.scoreX = json.value("score_x", hud.scoreX);
            hud.textY = json.value("text_y", hud.textY);
            hud.textSize = json.value("text_size", hud.textSize);
            hud.scoreDigits = json.value("score_digits", hud.scoreDigits);
            hud.outAlpha = json.value("out_alpha", hud.outAlpha);
            const nlohmann::json gameOver = json.value("game_over", nlohmann::json::object());
            const nlohmann::json paused = json.value("paused", nlohmann::json::object());
            const nlohmann::json boss = json.value("boss_bar", nlohmann::json::object());

            hud.gameOverText = gameOver.value("text", hud.gameOverText);
            hud.gameOverSize = gameOver.value("size", hud.gameOverSize);
            hud.gameOverY = gameOver.value("y", hud.gameOverY);
            hud.gameOverDim = gameOver.value("dim", hud.gameOverDim);
            hud.pausedText = paused.value("text", hud.pausedText);
            hud.pausedSize = paused.value("size", hud.pausedSize);
            hud.pausedY = paused.value("y", hud.pausedY);
            hud.pausedByText = paused.value("by_text", hud.pausedByText);
            hud.pausedBySize = paused.value("by_size", hud.pausedBySize);
            hud.pausedByY = paused.value("by_y", hud.pausedByY);
            hud.pausedDim = paused.value("dim", hud.pausedDim);
            hud.bossText = boss.value("text", hud.bossText);
            hud.bossTextSize = boss.value("text_size", hud.bossTextSize);
            hud.bossTextGap = boss.value("text_gap", hud.bossTextGap);
            hud.bossBarW = boss.value("w", hud.bossBarW);
            hud.bossBarH = boss.value("h", hud.bossBarH);
            hud.bossBarBottom = boss.value("bottom", hud.bossBarBottom);
            hud.bossBorder = boss.value("border", hud.bossBorder);
            if (hud.shipScale <= 0.f || hud.textSize <= 0 || hud.gameOverSize <= 0 || hud.pausedSize <= 0 || hud.pausedBySize <= 0
                || hud.bossTextSize <= 0 || hud.scoreDigits < 0 || hud.bossBarW <= 2.f * hud.bossBorder
                || hud.bossBarH <= 2.f * hud.bossBorder || hud.bossBorder < 0.f)
                throw std::runtime_error("\"hud\": sizes above 0, a boss bar larger than its border");
        }

        void readChat(const nlohmann::json &json, ChatVisual &chat)
        {
            chat.x = json.value("x", chat.x);
            chat.w = json.value("w", chat.w);
            chat.padding = json.value("padding", chat.padding);
            chat.textSize = json.value("text_size", chat.textSize);
            chat.rowH = json.value("row_h", chat.rowH);
            chat.maxRows = json.value("max_rows", chat.maxRows);
            chat.inputY = json.value("input_y", chat.inputY);
            chat.inputH = json.value("input_h", chat.inputH);
            chat.showTime = json.value("show_time", chat.showTime);
            chat.fadeTime = json.value("fade_time", chat.fadeTime);
            chat.boxAlpha = json.value("box_alpha", chat.boxAlpha);
            chat.inputAlpha = json.value("input_alpha", chat.inputAlpha);
            if (chat.w <= 2.f * chat.padding || chat.textSize <= 0 || chat.rowH <= 0.f || chat.maxRows == 0 || chat.inputH <= 0.f
                || chat.fadeTime <= 0.f || chat.showTime < chat.fadeTime)
                throw std::runtime_error("\"chat\": a box wider than its padding, sizes above 0, show_time of fade_time or more");
        }

        ExplosionVisual readExplosion(const nlohmann::json &explosion, const char *name)
        {
            ExplosionVisual visual;

            try {
                visual.sheet = explosion.at("sheet").get<std::string>();
                visual.scale = explosion.value("scale", visual.scale);
                visual.frameTime = explosion.value("frame_time", visual.frameTime);
                visual.sound = explosion.value("sound", "");
                visual.volume = explosion.value("volume", visual.volume);
                for (const nlohmann::json &frame : explosion.at("frames")) {
                    const std::vector<float> rect = frame.get<std::vector<float>>();

                    if (rect.size() != 4 || rect[2] <= 0.f || rect[3] <= 0.f)
                        throw std::runtime_error("a frame is [x, y, w, h], with w and h above 0");
                    visual.frames.push_back({rect[0], rect[1], rect[2], rect[3]});
                }
                if (visual.sheet.empty() || visual.frames.empty() || visual.scale <= 0.f || visual.frameTime <= 0.f)
                    throw std::runtime_error("a sheet, frames, and a scale and frame_time above 0");
            } catch (const std::exception &e) {
                throw std::runtime_error(std::string("\"explosions\": \"") + name + "\": " + e.what());
            }
            return visual;
        }
    }

    Visuals Visuals::load(const std::string &path)
    {
        std::ifstream file(path);

        if (!file)
            throw std::runtime_error(path + ": cannot open the visuals file");
        Visuals visuals;

        try {
            const nlohmann::json root = nlohmann::json::parse(file);
            const nlohmann::json colors = root.value("colors", nlohmann::json::object());
            const nlohmann::json explosions = root.at("explosions");
            const nlohmann::json shots = root.value("shots", nlohmann::json::object());
            const nlohmann::json names = root.value("name_tags", nlohmann::json::object());
            const nlohmann::json starfield = root.value("starfield", nlohmann::json::object());
            const nlohmann::json hud = root.value("hud", nlohmann::json::object());
            const nlohmann::json tilt = root.value("ship_tilt", nlohmann::json::object());
            const nlohmann::json chat = root.value("chat", nlohmann::json::object());

            const nlohmann::json screen = root.value("screen", nlohmann::json::object());

            visuals.screenWidth = screen.value("width", visuals.screenWidth);
            visuals.screenHeight = screen.value("height", visuals.screenHeight);
            if (visuals.screenWidth <= 0 || visuals.screenHeight <= 0)
                throw std::runtime_error("\"screen\": a width and a height above 0");
            visuals.font = root.value("font", visuals.font);
            visuals.self = readColor(colors, "self", visuals.self);
            visuals.other = readColor(colors, "other", visuals.other);
            visuals.gameOver = readColor(colors, "game_over", visuals.gameOver);
            visuals.paused = readColor(colors, "paused", visuals.paused);
            visuals.boss = readColor(colors, "boss", visuals.boss);
            visuals.frame = readColor(colors, "frame", visuals.frame);
            visuals.explosionLayer = explosions.value("layer", visuals.explosionLayer);
            visuals.smallExplosion = readExplosion(explosions.at("small"), "small");
            visuals.bigExplosion = readExplosion(explosions.at("big"), "big");
            visuals.ownShotVolume = shots.value("own_volume", visuals.ownShotVolume);
            visuals.otherShotVolume = shots.value("other_volume", visuals.otherShotVolume);
            visuals.nameSize = names.value("size", visuals.nameSize);
            visuals.nameLayer = names.value("layer", visuals.nameLayer);
            visuals.nameAlpha = names.value("alpha", visuals.nameAlpha);
            visuals.nameGap = names.value("gap", visuals.nameGap);
            readHud(hud, visuals.hud);
            readChat(chat, visuals.chat);
            visuals.tilt.moveThreshold = tilt.value("move_threshold", visuals.tilt.moveThreshold);
            visuals.tilt.holdTime = tilt.value("hold_time", visuals.tilt.holdTime);
            visuals.tilt.fullTiltTime = tilt.value("full_tilt_time", visuals.tilt.fullTiltTime);
            if (visuals.tilt.moveThreshold < 0.f || visuals.tilt.holdTime < 0.f || visuals.tilt.fullTiltTime <= 0.f)
                throw std::runtime_error("\"ship_tilt\": times and threshold of 0 or more, full_tilt_time above 0");
            visuals.starLayer = starfield.value("layer", visuals.starLayer);
            for (const nlohmann::json &layer : starfield.value("layers", nlohmann::json::array())) {
                StarLayerVisual stars;

                stars.count = layer.at("count").get<int>();
                stars.size = layer.at("size").get<float>();
                stars.speed = layer.at("speed").get<float>();
                stars.shade = layer.value("shade", stars.shade);
                if (stars.count < 0 || stars.size <= 0.f)
                    throw std::runtime_error("\"starfield\": a count of 0 or more and a size above 0");
                visuals.stars.push_back(stars);
            }
            if (visuals.nameSize <= 0)
                throw std::runtime_error("\"name_tags\": a size above 0");
        } catch (const std::exception &e) {
            throw std::runtime_error(path + ": " + e.what());
        }
        return visuals;
    }
}
