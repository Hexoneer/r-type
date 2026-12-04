# Games as data: `engine-run`

A game does not need a line of C++ to run on the engine. `engine-run` reads a folder: a `game.json`, JSON entity
templates and Python systems. Doodle Jump (`games/doodlejump/`) is made that way.

```sh
cmake -S engine -B build-engine && cmake --build build-engine -j2 --target engine-run
./build-engine/engine-run games/doodlejump                       # play
./build-engine/engine-run games/doodlejump --headless --frames 600   # no window, 600 frames (exit code 3 if no quit)
```

## `game.json`

```json
{
  "window":     { "title": "My game", "width": 480, "height": 800 },
  "assets":     [ { "type": "texture", "dir": "assets/sprites", "extensions": [".png"] } ],
  "preload":    ["texture", "sound"],
  "controls":   { "left": ["LEFT", "A"], "start": ["SPACE"] },
  "components": { "Jumper": { "jump_speed": 900 }, "Platform": {} },
  "scripts":    { "dir": "scripts", "systems": [ { "module": "gravity", "phase": "Logic" } ] },
  "entities":   "entities.json",
  "start":      ["Background", "Player"]
}
```

- Without `window` the game runs without a window, sound or keys (tests, servers).
- `controls` names the actions the scripts read with `ecs.down("left")`; the keys are names like `"LEFT"`, `"A"`, `"SPACE"`.
- `components`: the components **of the game**. Each has default fields; an entity template can override them.
  An empty one is a tag. An unknown field is an error at start.
- `scripts.systems`: Python modules run in this order, in the phase named (`Input`, `Logic`, `Physics` after the
  collisions of the tick, `Render`). A module has `update(dt)` and may have `init()`, called once before the first update.

## Entity templates

The entity file also declares the collision `layers` and which pairs of them collide (the engine's
`CollisionSystem` reports the overlapping boxes of the allowed pairs); a `Rigidbody2D` names its layer. The file is
checked at start: an unknown layer or a missing field is reported with the name of the entity.

```json
{ "layers": ["player", "platform"], "collisions": [["player", "platform"]],
  "entities": [ { "name": "Player", "components": {
    "Transform2D": { "x": 216, "y": 600 }, "Sprite": { "url": "player", "layer": 5 },
    "Rigidbody2D": { "w": 50, "h": 50, "layer": "player" }, "Jumper": { "jump_speed": 950 } } } ] }
```

Engine components: `Transform2D` (`x`, `y`, `scale_x`, `scale_y`), `Rect` (`width`, `height`, `layer`, `color`), `Sprite`
(`url`, `source: [x, y, w, h]`, `layer`, `flip_x`, `color`), `Text` (`text`, `size`, `layer`, `align`, `font`, `color`),
`Rigidbody2D` (`w`, `h`, `layer`: a name of `layers`, optional `hitboxes`: `[{x, y, w, h}]` boxes inside it that are the real shape), `Velocity`, `Script` (a script attached to one entity, with
`create(entity)` returning an object with `on_update(dt)`).

## The Python module `ecs`

See `engine/modules/ecs_scripting/EcsScripting.hpp`: `query`, `has`, `get`, `add`, `remove`, `spawn`, `transform`,
`rect`, `sprite`, `text`, `body`, `down`, `pressed`, `released`, `collisions`, `play`, `stop`, `play_music`, `quit`,
`WIDTH`, `HEIGHT`; with `engine.destroy(e)` and `engine.is_alive(e)`.

## Tests

`engine/tests/fixtures/mini_game` is a game with no window made only of JSON and Python; the CTest `runner` runs it
with `engine-run` and its scripts check the components, the queries and the collisions.
