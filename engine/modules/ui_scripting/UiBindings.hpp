/*
** R-Type
** File description:
** UiBindings
*/

#pragma once

#include "Ui.hpp"

/**
 * @brief Python module `ui`: the screens of the UI module from the scripts.
 *
 * @code{.py}
 *   import ui
 *   ui.load_screen("ui/my_screen.json"); ui.show("my_screen")
 *   ui.set_text("score", "0042"); ui.set_items("rows", [["ROOM 01", "OPEN"], ...])
 *   for event in ui.events(): if event.action == "play": ...
 * @endcode
 *
 * See docs/ui.md for every function.
 */
namespace UiBindings {
    /// @brief Sets the Ui the module works on; to call before a script imports it.
    /// Its events are kept for ui.events().
    /// @param ui The Ui driven by the scripts.
    void bind(Ui &ui);
}
