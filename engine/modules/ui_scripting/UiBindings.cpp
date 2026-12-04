/*
** R-Type
** File description:
** UiBindings
*/

#include "UiBindings.hpp"
#include <deque>
#include <pybind11/embed.h>
#include <pybind11/stl.h>
#include <stdexcept>

namespace py = pybind11;

namespace {
    // The events since the last ui.events(), the oldest dropped past this.
    constexpr std::size_t MAX_EVENTS = 64;

    Ui *g_ui = nullptr;
    std::deque<UiEvent> g_events;

    Ui &ui()
    {
        if (!g_ui)
            throw std::runtime_error("no UI bound to the ui module");
        return *g_ui;
    }

    // A row: a list of texts, or {"cells": [...], "action": ..., "dim": ..., "highlight": ..., "selectable": ...}.
    // A cell: a text, or {"text": ..., "color": ..., "size": ...} or {"icons": n}.
    UiCell toCell(const py::handle &cell)
    {
        if (py::isinstance<py::str>(cell))
            return UiCell(cell.cast<std::string>());
        const py::dict d = cell.cast<py::dict>();

        if (d.contains("icons"))
            return UiCell::filled(d["icons"].cast<int>());
        return UiCell(d.contains("text") ? d["text"].cast<std::string>() : "", d.contains("color") ? d["color"].cast<std::string>() : "",
                      d.contains("size") ? d["size"].cast<int>() : 0);
    }

    UiListItem toRow(const py::handle &row)
    {
        UiListItem item;

        if (py::isinstance<py::dict>(row)) {
            const py::dict d = row.cast<py::dict>();

            for (const py::handle &cell : d["cells"])
                item.cells.push_back(toCell(cell));
            item.action = d.contains("action") ? d["action"].cast<std::string>() : "";
            item.dim = d.contains("dim") && d["dim"].cast<bool>();
            item.highlight = d.contains("highlight") && d["highlight"].cast<bool>();
            item.selectable = !d.contains("selectable") || d["selectable"].cast<bool>();
            return item;
        }
        for (const py::handle &cell : row)
            item.cells.push_back(toCell(cell));
        return item;
    }
}

void UiBindings::bind(Ui &target)
{
    g_ui = &target;
    g_events.clear();
    target.addListener([&target](const UiEvent &event) {
        if (g_ui != &target)
            return;
        g_events.push_back(event);
        if (g_events.size() > MAX_EVENTS)
            g_events.pop_front();
    });
}

PYBIND11_EMBEDDED_MODULE(ui, m)
{
    py::class_<UiEvent>(m, "Event")
        .def_property_readonly("kind", [](const UiEvent &e) {
            return e.kind == UiEvent::Kind::Action ? "action" : e.kind == UiEvent::Kind::Change ? "change" : "back";
        })
        .def_readonly("action", &UiEvent::action)
        .def_readonly("id", &UiEvent::id)
        .def_readonly("item", &UiEvent::item)
        .def_readonly("value", &UiEvent::value);

    m.def("load_screen", [](const std::string &path) { ui().loadScreen(path); });
    m.def("has_screen", [](const std::string &name) { return ui().hasScreen(name); });
    m.def("show", [](const std::string &name) { ui().show(name); });
    m.def("hide", [] { ui().hide(); });
    m.def("current", [] { return ui().current(); });
    m.def("set_overlay", [](bool overlay) { ui().setOverlay(overlay); });

    m.def("set_text", [](const std::string &id, const std::string &text) { ui().setText(id, text); });
    m.def("set_visible", [](const std::string &id, bool visible) { ui().setVisible(id, visible); });
    m.def("set_enabled", [](const std::string &id, bool enabled) { ui().setEnabled(id, enabled); });
    m.def("set_value", [](const std::string &id, int value) { ui().setValue(id, value); });
    m.def("value", [](const std::string &id) { return ui().value(id); });
    m.def("set_choices", [](const std::string &id, std::vector<std::string> values, std::size_t index) {
        ui().setChoices(id, std::move(values), index);
    }, py::arg("id"), py::arg("values"), py::arg("index") = 0);
    m.def("choice", [](const std::string &id) { return ui().choice(id); });
    m.def("set_field", [](const std::string &id, const std::string &text) { ui().setField(id, text); });
    m.def("field", [](const std::string &id) { return ui().field(id); });
    m.def("set_items", [](const std::string &id, const py::list &rows) {
        std::vector<UiListItem> items;

        for (const py::handle &row : rows)
            items.push_back(toRow(row));
        ui().setItems(id, std::move(items));
    });

    m.def("focus", [](const std::string &id, int item) { return ui().focus(id, item); }, py::arg("id"), py::arg("item") = -1);
    m.def("focused", [] { return py::make_tuple(ui().focusedId(), ui().focusedItem()); });
    m.def("play_sound", [](const std::string &name) { ui().playSound(name); });
    // What happened since the last call: validated buttons and rows, moved sliders, Back.
    m.def("events", [] {
        std::vector<UiEvent> events(g_events.begin(), g_events.end());

        g_events.clear();
        return events;
    });
}
