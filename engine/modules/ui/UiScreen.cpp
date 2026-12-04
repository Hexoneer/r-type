/*
** R-Type
** File description:
** UiScreen
*/

#include "UiScreen.hpp"
#include <fstream>
#include <stdexcept>
#include <unordered_map>

namespace {
    const std::unordered_map<std::string, UiWidget::Type> TYPES = {
        {"label", UiWidget::Type::Label}, {"title", UiWidget::Type::Title}, {"rect", UiWidget::Type::Rect},
        {"panel", UiWidget::Type::Panel}, {"button", UiWidget::Type::Button}, {"slider", UiWidget::Type::Slider},
        {"choice", UiWidget::Type::Choice}, {"field", UiWidget::Type::Field}, {"list", UiWidget::Type::List},
    };

    UiIcons readIcons(const nlohmann::json &j)
    {
        UiIcons icons;

        icons.sheet = j.at("sheet").get<std::string>();
        icons.x = j.at("x").get<float>();
        icons.y = j.at("y").get<float>();
        icons.w = j.at("w").get<float>();
        icons.h = j.at("h").get<float>();
        icons.rowStep = j.value("row_step", icons.rowStep);
        icons.slots = j.value("slots", icons.slots);
        icons.spacing = j.value("spacing", icons.w);
        icons.scale = j.value("scale", icons.scale);
        icons.emptyAlpha = j.value("empty_alpha", icons.emptyAlpha);
        return icons;
    }

    UiWidget readWidget(const nlohmann::json &j)
    {
        UiWidget w;
        const std::string type = j.at("type").get<std::string>();
        auto it = TYPES.find(type);

        if (it == TYPES.end())
            throw std::runtime_error("unknown type \"" + type + "\"");
        w.type = it->second;
        w.id = j.value("id", "");
        w.text = j.value("text", "");
        w.action = j.value("action", "");
        w.sound = j.value("sound", "select");
        if (j.contains("color")) {
            if (j["color"].is_string())
                w.color = j["color"].get<std::string>();
            else
                w.rawColor = j["color"];
        }
        w.x = j.value("x", w.x);
        w.y = j.value("y", w.y);
        w.w = j.value("w", w.w);
        w.h = j.value("h", w.h);
        w.size = j.value("size", w.size);
        const std::string align = j.value("align", "left");

        if (align == "center")
            w.align = UiWidget::Align::Center;
        else if (align == "right")
            w.align = UiWidget::Align::Right;
        else if (align != "left")
            throw std::runtime_error("\"align\" is \"left\", \"center\" or \"right\"");
        w.blink = j.value("blink", false);
        w.hidden = j.value("hidden", false);
        if (j.contains("bar")) {
            w.barX = j["bar"].at("x").get<float>();
            w.barW = j["bar"].at("w").get<float>();
        }
        w.valueX = j.value("value_x", w.valueX);
        w.min = j.value("min", w.min);
        w.max = j.value("max", w.max);
        w.step = j.value("step", w.step);
        w.suffix = j.value("suffix", "");
        w.values = j.value("values", std::vector<std::string>{});
        w.rule = j.value("rule", "");
        w.password = j.value("password", false);
        w.maxLength = j.value("max_length", w.maxLength);
        w.rowSpacing = j.value("row_spacing", w.rowSpacing);
        w.visibleRows = j.value("visible_rows", w.visibleRows);
        for (const nlohmann::json &c : j.value("columns", nlohmann::json::array())) {
            UiColumn column;

            column.x = c.at("x").get<float>();
            column.centered = c.value("align", "left") == "center";
            if (c.contains("icons"))
                column.icons = readIcons(c["icons"]);
            w.columns.push_back(column);
        }
        if (j.contains("scroll_mark_x"))
            w.scrollMarkX = j["scroll_mark_x"].get<float>();
        w.selectable = j.value("selectable", true);

        if (w.size <= 0 || w.step <= 0 || w.max < w.min || w.visibleRows == 0 || w.rowSpacing <= 0.f)
            throw std::runtime_error("a size, step, visible_rows and row_spacing above 0, and min <= max");
        if ((w.type == UiWidget::Type::Rect || w.type == UiWidget::Type::Panel) && (w.w <= 0.f || w.h <= 0.f))
            throw std::runtime_error("a rect or panel needs a w and h above 0");
        if (w.type == UiWidget::Type::List && w.columns.empty())
            throw std::runtime_error("a list needs \"columns\"");
        if (w.focusable() && w.id.empty() && w.action.empty())
            throw std::runtime_error("a focusable widget needs an \"id\" or an \"action\"");
        return w;
    }
}

bool UiWidget::focusable() const
{
    return !hidden && (type == Type::Button || type == Type::Slider || type == Type::Choice || type == Type::Field
                       || (type == Type::List && selectable));
}

UiScreen UiScreen::parse(const nlohmann::json &root)
{
    UiScreen screen;

    screen.name = root.at("name").get<std::string>();
    screen.back = root.value("back", "");
    screen.overlay = root.value("overlay", false);
    std::size_t index = 0;

    for (const nlohmann::json &widget : root.at("widgets")) {
        try {
            screen.widgets.push_back(readWidget(widget));
        } catch (const std::exception &e) {
            const std::string name = widget.is_object() && widget.contains("id") ? "\"" + widget["id"].get<std::string>() + "\""
                                                                               : "#" + std::to_string(index);

            throw std::runtime_error("widget " + name + ": " + e.what());
        }
        ++index;
    }
    return screen;
}

UiScreen UiScreen::load(const std::string &path)
{
    std::ifstream file(path);

    if (!file)
        throw std::runtime_error(path + ": cannot open the screen");
    try {
        return parse(nlohmann::json::parse(file));
    } catch (const std::exception &e) {
        throw std::runtime_error(path + ": " + e.what());
    }
}
