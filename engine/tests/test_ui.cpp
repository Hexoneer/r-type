/*
** R-Type
** File description:
** test_ui
*/

// Engine UI module: screens in JSON, navigation, events, what is drawn (no window).
#include "Ui.hpp"
#include "Rect.hpp"
#include "Sprite.hpp"
#include "Text.hpp"
#include "TestUtils.hpp"

#include <stdexcept>
#include <string>

namespace {
    const nlohmann::json THEME = nlohmann::json::parse(R"({
        "font": "f",
        "colors": { "text": [200, 200, 200], "selected": [255, 220, 60], "dim": [100, 100, 100], "hint": [120, 150, 200],
                    "panel": [5, 9, 26, 235], "frame": [35, 110, 190], "highlight": [25, 45, 115, 190], "on": [0, 255, 0] },
        "title_layers": [ { "shift": 0.0625, "color": [0, 0, 0] }, { "shift": 0, "color": "text" } ],
        "cursor": { "sheet": "ship", "x": 66, "y": 0, "w": 33, "h": 17, "scale": 2 },
        "sounds": { "move": "m", "select": "s", "back": "b", "volume": 0.5 },
        "overlay": { "layer": 10, "dim": 150 }
    })");

    const nlohmann::json MENU = nlohmann::json::parse(R"({
        "name": "menu", "back": "quit",
        "widgets": [
            { "type": "title", "text": "GAME", "y": 100, "size": 64 },
            { "type": "label", "id": "status", "x": 640, "y": 600, "align": "center", "blink": true },
            { "type": "button", "action": "play", "text": "PLAY", "x": 640, "y": 300, "align": "center" },
            { "type": "slider", "id": "music", "text": "MUSIC", "x": 100, "value_x": 300, "y": 360, "step": 10, "suffix": "%" },
            { "type": "choice", "id": "display", "text": "DISPLAY", "x": 100, "value_x": 300, "y": 400, "values": ["WINDOWED", "FULLSCREEN"] },
            { "type": "field", "id": "name", "text": "NAME", "x": 100, "y": 440, "w": 300, "h": 50, "max_length": 4 },
            { "type": "button", "id": "hidden", "text": "SECRET", "hidden": true },
            { "type": "list", "id": "rooms", "x": 100, "y": 500, "row_spacing": 40, "visible_rows": 2, "action": "join",
              "bar": { "x": 90, "w": 500 }, "scroll_mark_x": 600,
              "columns": [ { "x": 120 }, { "x": 300, "icons": { "sheet": "ship", "x": 0, "y": 0, "w": 10, "h": 10, "slots": 4 } } ] },
            { "type": "button", "id": "back", "text": "BACK", "sound": "back" }
        ]
    })");

    std::size_t count(Registry &r, std::type_index type)
    {
        return r.getEntitiesWith({type}).size();
    }

    bool hasText(Registry &r, const std::string &content)
    {
        for (EntityHandle h : r.getEntitiesWith({typeid(Text)}))
            if (r.getComponent<Text>(h)->text == content)
                return true;
        return false;
    }

    template <typename F>
    bool throws(F &&f)
    {
        try {
            f();
        } catch (const std::runtime_error &) {
            return true;
        }
        return false;
    }
}

int main()
{
    Registry r;
    Ui ui(UiTheme::parse(THEME));

    ui.addScreen(UiScreen::parse(MENU));
    CHECK(ui.hasScreen("menu") && !ui.shown());
    CHECK(throws([&] { ui.show("missing"); }));

    // Shown: the first focusable widget is selected; the hidden button and the empty list are skipped.
    ui.show("menu");
    ui.refresh(r);
    CHECK(ui.focusedId() == "play" && ui.focusCount() == 5);
    CHECK(hasText(r, "GAME") && hasText(r, "PLAY") && hasText(r, "0%") && hasText(r, "WINDOWED"));
    CHECK(!hasText(r, "SECRET"));
    CHECK(count(r, typeid(Sprite)) == 1);   // the cursor

    // Content by id.
    ui.setText("status", "HELLO");
    ui.setItems("rooms", {UiListItem{{UiCell("ROOM 1"), UiCell::filled(2)}, "", false, false, true},
                          UiListItem{{UiCell("ROOM 2"), UiCell::filled(4)}, "", true, false, true},
                          UiListItem{{UiCell("ROOM 3"), UiCell::filled(0)}, "full", false, false, true}});
    ui.refresh(r);
    CHECK(hasText(r, "HELLO") && hasText(r, "ROOM 1") && hasText(r, "ROOM 2") && !hasText(r, "ROOM 3"));   // 2 visible rows
    CHECK(hasText(r, "v") && !hasText(r, "^"));
    CHECK(count(r, typeid(Sprite)) == 1 + 2 * 4);   // cursor + 4 icons per visible row
    CHECK(ui.focusCount() == 8);

    // Navigation and events.
    ui.confirm();
    std::vector<UiEvent> events = ui.takeEvents();
    CHECK(events.size() == 1 && events[0].kind == UiEvent::Kind::Action && events[0].action == "play");
    CHECK(ui.takeSounds() == std::vector<std::string>{"s"});
    ui.move(1);
    CHECK(ui.focusedId() == "music" && ui.takeSounds() == std::vector<std::string>{"m"});
    ui.adjust(1);
    ui.adjust(1);
    ui.adjust(-1);
    events = ui.takeEvents();
    CHECK(events.size() == 3 && events[2].kind == UiEvent::Kind::Change && events[2].id == "music" && events[2].value == 10);
    CHECK(ui.value("music") == 10);
    ui.adjust(-1);
    ui.adjust(-1);   // already at min: no event
    CHECK(ui.takeEvents().size() == 1 && ui.value("music") == 0);
    ui.move(1);
    ui.confirm();    // a choice: validate = next value
    CHECK(ui.choice("display") == 1 && ui.takeEvents()[0].value == 1);
    ui.setEnabled("display", false);
    ui.adjust(1);
    CHECK(ui.choice("display") == 1 && ui.takeEvents().empty());

    // Fields: typed text, filter, max length, erase; validating one without action goes to the next widget.
    ui.move(1);
    CHECK(ui.editing() && ui.focusedId() == "name");
    ui.setFilter("name", [](char c) { return c != '!'; });
    ui.type("ab!cdef");
    CHECK(ui.field("name") == "abcd");
    ui.erase();
    CHECK(ui.field("name") == "abc");
    ui.takeEvents();
    ui.confirm();
    CHECK(ui.focusedId() == "rooms" && ui.focusedItem() == 0 && !ui.editing());

    // Lists: the row action, else the list one; the selection scrolls.
    ui.confirm();
    events = ui.takeEvents();
    CHECK(events.size() == 1 && events[0].action == "join" && events[0].id == "rooms" && events[0].item == 0);
    ui.move(1);
    ui.move(1);
    ui.refresh(r);
    CHECK(ui.focusedItem() == 2 && hasText(r, "ROOM 3") && !hasText(r, "ROOM 1") && hasText(r, "^"));
    ui.confirm();
    CHECK(ui.takeEvents()[0].action == "full");
    // New rows: the selection stays on the same row index (or the last one).
    ui.setItems("rooms", {UiListItem{{UiCell("A")}, "", false, false, true}});
    CHECK(ui.focusedId() == "rooms" && ui.focusedItem() == 0);
    CHECK(ui.focus("back") && ui.focusedId() == "back");
    ui.takeSounds();
    ui.confirm();
    CHECK(ui.takeSounds() == std::vector<std::string>{"b"});
    ui.move(1);
    CHECK(ui.focusedId() == "play");   // wraps around

    // Back: the "back" of the screen.
    ui.takeEvents();
    ui.back();
    events = ui.takeEvents();
    CHECK(events.size() == 1 && events[0].kind == UiEvent::Kind::Back && events[0].action == "quit");

    // Overlay: every layer raised, the game dimmed under it.
    ui.setOverlay(true);
    ui.refresh(r);
    bool raised = true;
    for (EntityHandle h : r.getEntitiesWith({typeid(Text)}))
        raised = raised && r.getComponent<Text>(h)->layer >= 10;
    CHECK(raised);
    bool dimmed = false;
    for (EntityHandle h : r.getEntitiesWith({typeid(Rect)}))
        dimmed = dimmed || (r.getComponent<Rect>(h)->layer == 9 && r.getComponent<Rect>(h)->a == 150);
    CHECK(dimmed);

    // Another screen: its own first widget, whatever was selected on this one.
    UiScreen other = UiScreen::parse(nlohmann::json::parse(R"({"name": "other", "widgets": [
        {"type": "label", "text": "A"}, {"type": "label", "text": "B"}, {"type": "label", "text": "C"},
        {"type": "button", "action": "x"}, {"type": "button", "action": "y"}, {"type": "button", "action": "z"}]})"));
    ui.addScreen(other);
    ui.show("menu");
    ui.focus("display");
    ui.show("other");
    CHECK(ui.focusedId() == "x");
    ui.show("menu");

    // Hidden: nothing left drawn.
    ui.hide();
    ui.refresh(r);
    CHECK(count(r, typeid(Text)) == 0 && count(r, typeid(Rect)) == 0 && count(r, typeid(Sprite)) == 0);

    // Wrong files: refused with the widget named.
    CHECK(throws([] { UiScreen::parse(nlohmann::json::parse(R"({"name": "x", "widgets": [{"type": "nope"}]})")); }));
    CHECK(throws([] { UiScreen::parse(nlohmann::json::parse(R"({"name": "x", "widgets": [{"type": "button", "text": "A"}]})")); }));
    CHECK(throws([] { UiScreen::parse(nlohmann::json::parse(R"({"name": "x", "widgets": [{"type": "list", "id": "l"}]})")); }));
    CHECK(throws([] { UiTheme::parse(nlohmann::json::parse(R"({"colors": {"text": [1, 2, 3]}})")); }));
    CHECK(throws([] { UiScreen::load("missing.json"); }));
    return TEST_MAIN_END();
}
