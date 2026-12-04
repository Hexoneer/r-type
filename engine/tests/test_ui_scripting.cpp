/*
** R-Type
** File description:
** test_ui_scripting
*/

// Python module `ui`: a screen loaded, filled and driven from a script.
#include "UiBindings.hpp"
#include "Text.hpp"
#include "TestUtils.hpp"

#include <filesystem>
#include <fstream>
#include <pybind11/embed.h>
#include <pybind11/stl.h>

namespace py = pybind11;

int main()
{
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "rtype_test_ui_scripting";
    std::filesystem::create_directories(dir);
    const std::string screen = (dir / "shop.json").string();
    std::ofstream(screen, std::ios::trunc) << R"({"name": "shop", "back": "close", "widgets": [
        {"type": "label", "id": "gold", "x": 10, "y": 10},
        {"type": "list", "id": "items", "action": "buy", "columns": [{"x": 10}, {"x": 200}]},
        {"type": "slider", "id": "qty", "min": 1, "max": 5, "step": 1}]})";

    Registry r;
    Ui ui(UiTheme::parse(nlohmann::json::parse(R"({"colors": {"text": [1, 1, 1], "selected": [2, 2, 2], "dim": [3, 3, 3],
        "panel": [4, 4, 4], "frame": [5, 5, 5], "highlight": [6, 6, 6], "gold": [255, 200, 0]}})")));
    UiBindings::bind(ui);
    py::scoped_interpreter python;
    py::dict scope;

    scope["path"] = screen;
    py::exec(R"(
import ui
ui.load_screen(path)
ui.set_text("gold", "120 GOLD")
ui.set_items("items", [["SWORD", "50"], {"cells": [{"text": "SHIELD", "color": "gold"}, "80"], "action": "buy_shield", "dim": True}])
ui.set_value("qty", 1)
ui.show("shop")
)", scope);
    ui.refresh(r);
    CHECK(ui.current() == "shop" && ui.focusedId() == "items" && ui.focusedItem() == 0);
    bool shown = false;
    for (EntityHandle h : r.getEntitiesWith({typeid(Text)}))
        shown = shown || r.getComponent<Text>(h)->text == "120 GOLD";
    CHECK(shown);

    // The player picks the second row, raises the quantity and leaves: the script reads it all.
    ui.move(1);
    ui.confirm();
    ui.move(1);
    ui.adjust(1);
    ui.back();
    py::exec(R"(
events = ui.events()
summary = [(e.kind, e.action, e.id, e.item, e.value) for e in events]
again = ui.events()
)", scope);
    const auto summary = scope["summary"].cast<std::vector<std::tuple<std::string, std::string, std::string, int, int>>>();
    CHECK(summary.size() == 3);
    CHECK(summary[0] == std::make_tuple(std::string("action"), std::string("buy_shield"), std::string("items"), 1, 0));
    CHECK(summary[1] == std::make_tuple(std::string("change"), std::string(""), std::string("qty"), -1, 2));
    CHECK(std::get<0>(summary[2]) == "back" && std::get<1>(summary[2]) == "close");
    CHECK(scope["again"].cast<py::list>().size() == 0);
    // The game still gets them too.
    CHECK(ui.takeEvents().size() == 3);
    using Focus = std::pair<std::string, int>;
    const Focus focused = py::eval("ui.focused()", scope).cast<Focus>();
    CHECK(focused.first == "qty" && focused.second == -1);

    std::filesystem::remove_all(dir);
    return TEST_MAIN_END();
}
