# UI module: screens in JSON

`engine/modules/ui` draws menus the way Godot or Unity do: a screen is a JSON file listing its
widgets, the game fills what changes and reacts to what the player does. No drawing code per screen.
R-Type's menus are all made with it (`games/rtype/ui/`), and a script can make its own screens (`import ui`).

## 1. How it works

| Piece | Role |
| --- | --- |
| `UiTheme` | The look shared by every screen: `games/rtype/ui/theme.json`. |
| `UiScreen` | One screen: `games/rtype/ui/<name>.json`, its widgets from the back to the front. |
| `Ui` | Shows a screen, keeps the selection and the values, draws with `Text`, `Rect` and `Sprite`. |
| `UiSystem` | Each tick: the keys of the `InputSystem` move on the screen, then it is drawn. |

The game shows a screen (`ui.show("main")`), fills it by widget id (`setText`, `setItems`, `setValue`...)
and reads the events (`takeEvents()`):

| Event | When |
| --- | --- |
| `Action` | A button, a list row or a field with an `action` is validated (Enter). `action` is its action, else its id. |
| `Change` | A slider or a choice moved (`value`), a field changed (its length). |
| `Back` | Escape: `action` is the `back` of the screen. |

Keys: Up / Down move (on a field only the arrows and Tab, the letters are typed), Left / Right change a
slider or a choice, Enter validates, Escape is Back. The move and select sounds of the theme are played.

The ids are shared by every screen: a `status` label shows the same text on each screen that has one.

## 2. The theme: games/rtype/ui/theme.json

```json
{
  "font": "Audiowide-Regular",
  "colors": { "text": [200, 210, 230], "selected": [255, 220, 60], "dim": [110, 115, 140],
              "panel": [5, 9, 26, 235], "frame": [35, 110, 190], "highlight": [25, 45, 115, 190], "on": [90, 220, 120] },
  "title_layers": [ { "shift": 0.0625, "color": [5, 30, 40] }, { "shift": 0, "color": [40, 165, 175] } ],
  "cursor": { "sheet": "r-typesheet42", "x": 66, "y": 0, "w": 33, "h": 17, "scale": 2 },
  "sounds": { "move": "menu_move", "select": "menu_select", "back": "menu_back", "volume": 0.7 },
  "overlay": { "layer": 10, "dim": 150 }
}
```

| Field | Meaning |
| --- | --- |
| `colors` | Named colors (`[r, g, b]` or `[r, g, b, a]`). Required: `text`, `selected`, `dim`, `panel`, `frame`, `highlight`. Optional ones used when present: `hint` (field labels, scroll marks), `on` / `off` (slider segments), `field` (field boxes). Any other name can be used by a widget or a list cell. |
| `title_layers` | A title is drawn once per layer, shifted by `shift` x its size, in that color: a chrome look. |
| `cursor` | The sprite next to the selected widget (floats up and down: `amplitude`, `speed`). |
| `sounds` | Played on a move, a validation, a back. |
| `overlay` | A screen drawn over the game: its layers raised by `layer`, the game dimmed with `dim` black. |

`font`, `screen_width`, `screen_height`, `glyph_width`, `border`, `bar_padding` and `blink_speed` have defaults.

## 3. A screen: games/rtype/ui/<name>.json

```json
{
  "name": "pause",
  "back": "back",
  "overlay": true,
  "widgets": [
    { "type": "panel", "x": 440, "y": 165, "w": 400, "h": 430 },
    { "type": "title", "text": "PAUSED", "y": 190, "size": 64 },
    { "type": "button", "action": "resume", "text": "RESUME", "x": 640, "y": 315, "size": 36, "align": "center",
      "bar": { "x": 452, "w": 376 } }
  ]
}
```

Fields of every widget: `type`, `id` (to change it from the game), `x`, `y`, `size` (of its text),
`align` (`left`, `center`, `right`), `color` (a theme name or `[r, g, b]`), `hidden`.

| Type | Fields | Selectable |
| --- | --- | --- |
| `label` | `text`, `blink` | no |
| `title` | `text` (centered on `x`, the middle of the screen by default) | no |
| `rect` | `w`, `h` (`frame` color by default) | no |
| `panel` | `w`, `h`: a `panel` fill in a `frame` border | no |
| `button` | `text`, `action`, `sound` (`select`, `back` or `none` when validated) | yes |
| `slider` | `text`, `value_x`, `min`, `max`, `step`, `suffix` | yes |
| `choice` | `text`, `value_x`, `values` (or set by the game) | yes |
| `field` | `text`, `w`, `h`, `password`, `max_length`, `action` (none: Enter goes to the next widget) | yes |
| `list` | `columns`, `row_spacing`, `visible_rows`, `scroll_mark_x`, `action`, `selectable` | each row |

`bar: { "x", "w" }` on a selectable widget draws the highlight bar under it, the cursor at its left;
without it the cursor goes left of the text.

A list column is `{ "x": 280 }`, `{ "x": 640, "align": "center" }`, or a row of icons
`{ "x": 600, "icons": { "sheet", "x", "y", "w", "h", "row_step", "slots", "spacing", "scale" } }` (the
players of a room: one sprite per slot, faded past the filled ones). The rows come from the game.

## 4. From the code

```cpp
Ui ui;
ui.loadFolder("ui");                     // theme.json and every screen
// The actions of the game that move on the screens: up, down, left, right, select, back
UiControls controls{actionId(Action::Up), actionId(Action::Down), actionId(Action::Left),
                    actionId(Action::Right), actionId(Action::Select), actionId(Action::Back)};
scheduler.add<UiSystem>(Phase::Logic, ui, input, controls, [&audio](const std::string &s, float v) { audio.play(s, v); });

ui.setItems("rooms", {UiListItem{{UiCell("ROOM 01"), UiCell::filled(2), UiCell("OPEN", "on")}}});
ui.show("rooms");
for (const UiEvent &event : ui.takeEvents())
    if (event.kind == UiEvent::Kind::Action && event.id == "rooms")
        join(event.item);
```

Fill a screen before showing it: `show` selects its first selectable widget.

## 5. From Python

The client binds its `Ui` to the Python module `ui` (scripts of `games/rtype/scripts/client/`):

```python
import ui

ui.load_screen("games/rtype/ui/shop.json")
ui.set_text("gold", "120 GOLD")
ui.set_items("items", [["SWORD", "50"], {"cells": [{"text": "SHIELD", "color": "gold"}, "80"], "action": "buy_shield"}])
ui.show("shop")

for event in ui.events():          # since the last call
    if event.kind == "action" and event.action == "buy_shield":
        ...
```

| Function | |
| --- | --- |
| `load_screen(path)`, `has_screen(name)`, `show(name)`, `hide()`, `current()`, `set_overlay(bool)` | Screens. |
| `set_text`, `set_visible`, `set_enabled`, `set_value` / `value`, `set_choices(id, values, index)` / `choice`, `set_field` / `field` | Content by id. |
| `set_items(id, rows)` | A row: a list of cells, or `{"cells", "action", "dim", "highlight", "selectable"}`; a cell: a text, `{"text", "color", "size"}` or `{"icons": n}`. |
| `focus(id, item=-1)`, `focused()` | The selection: `(id, row)`. |
| `events()` | `Event`s since the last call: `kind` (`"action"`, `"change"`, `"back"`), `action`, `id`, `item`, `value`. The game gets them too. |
| `play_sound(name)` | A sound of `games/rtype/assets/sounds/sfx`. |

## 6. R-Type's screens

`games/rtype/ui/main.json`, `login.json`, `rooms.json`, `levels.json`, `options.json`, `scoreboard.json`,
`pause.json` and `ingame.json` (the footer while playing). The `Menu` of the client fills them (rooms,
scores, settings) and acts on their events; the rest of the client only talks to the `Menu`.
