# Writing gameplay scripts in Python

The server runs most of its game rules as Python scripts, embedded with
pybind11. The scripts live in `games/rtype/scripts/` and are imported when the first
room opens, so editing one needs no recompilation. The level scene
(`games/rtype/scenes/level1.json`, see the [scenes guide](scenes.md)) lists the ones a room runs.

The scripting module is built when `RTYPE_BUILD_SCRIPTING` is `ON` (the
default; it needs `python3-dev` on Linux, and on Windows a Python with
development files — installed automatically at configure time via
winget). The server cannot run without it: its game rules only exist as
scripts, so CMake refuses `OFF` unless the server is disabled too
(`-DRTYPE_BUILD_SERVER=OFF`).

## 1. Overview

| Piece | Role |
| --- | --- |
| `Script` | ECS component attaching a Python module to an entity. |
| `ScriptSystem` | Phase::Logic system: loads each `Script`, then calls its `on_update(dt)` every tick. |
| `GameBindingSystem` | Tells the scripts which room (`gamelogic`) they drive. Runs just before the `ScriptSystem`. |
| `rtype` module | The game components and the queries on them. |
| `game` module | The state and rules of the game: players, spawns, score. |
| `engine` module | The raw ECS: `create_entity`, `destroy`, `is_alive`, `entity_count`. |

The game rules are these scripts: `game_state`, `life_system`,
`player_system`, `shoot_system`, `missile_system`, `wave_system`,
`mob_system`, `enemy_shoot_system` and `bonus_system`, plus `physics/hit_system` (see below).
`weapons.py` is not a system: the weapons, items and damage shared by `shoot_system`, `missile_system`,
`bonus_system` and `hit_system`.

## 2. Add a script

### Step 1: create the file

The file name is the module name: `games/rtype/scripts/wobble_system.py`. It must define
`create(entity)`, returning an object with an `on_update(dt)` method (`dt` in
seconds). `create` is called once, on the first tick.

```python
import math

import game
import rtype


class WobbleSystem:
    def __init__(self, entity):
        self.entity = entity
        self.time = 0.0

    def on_update(self, dt):
        self.time += dt
        for h in rtype.moving(game.layer("monster")):
            body = rtype.get_body(h)
            body.y += math.sin(self.time * 3) * 100 * dt
            body.y = min(max(body.y, 0.0), game.FIELD_HEIGHT - body.h)


def create(entity):
    return WobbleSystem(entity)
```

See `games/rtype/scripts/mob_system.py` or `games/rtype/scripts/enemy_shoot_system.py` for real ones.

### Step 2: list it in the level scene

A room runs the scripts listed in `"scripts"` of its level scene, in the
order of the list: add the name, without `.py`, to `"logic"` in
`games/rtype/scenes/level1.json`. No C++ change and no rebuild (restart the server).

```json
"scripts": {
  "logic": ["game_state", "...", "wave_system", "wobble_system"],
  "physics": ["hit_system"]
}
```

- The server checks the list when it starts: a name without its file in
  `games/rtype/scripts/` stops it with an error (`no script games/rtype/scripts/<name>.py`).
- A file that no scene lists is not run, so a module like `_helpers.py` can
  hold code shared by several scripts.
- If one script must run before another, put it first in the list.

### System modules (the ECS way)

Besides the scripts attached to one entity, `ScriptSystem::addSystem("module")` runs a *system module*: a Python
module with an `update(dt)` function (and an optional `init()`, called once before the first update) that looks at
the entities itself, through the components it needs. That is what a game made with `engine-run` does, with the module
`ecs` (`ecs.query("Mover", "Transform2D")`): see [game_runner.md](game_runner.md).

### Scripts that read the collisions: `games/rtype/scripts/physics/`

The `"logic"` scripts (files of `games/rtype/scripts/`) run in `Phase::Logic`. The `"physics"`
ones (files of the sub-directory `games/rtype/scripts/physics/`) run in `Phase::Physics`, right
after the `CollisionSystem`, so they can read the collisions of the current tick
(`games/rtype/scripts/physics/hit_system.py` is the example). They are named `physics.<file>` by Python.

| Name (module `game`) | Description |
| --- | --- |
| `collisions()` | The collisions of this tick: a list of `(a, b, layer_a, layer_b)`, `layer_a <= layer_b`. |
| `allow_collision(layer_a, layer_b)` | Declares that two more layers collide, on top of the `"collisions"` of `games/rtype/entities.json`. Call it from `create()`. |

Both are only available to the scripts of `games/rtype/scripts/physics/`.

### Step 3: test it

- Start the server **from the repository root**: the `scripts` directory is
  looked up relative to the working directory.
- For an automatic test, copy `games/rtype/tests/test_script_game.cpp`: it builds a
  `gamelogic`, runs the scripts for a few ticks and uses `CHECK` on the result.
- Run `ctest --test-dir build` (add `-C Release` on Windows, see the README
  Build section).

## 3. What a script can use

### Module `rtype` (components)

| Name | Description |
| --- | --- |
| `get_body(h)` | Collision box: `x`, `y`, `w`, `h`, `layer`. |
| `get_velocity(h)` | `speed`, `gravity`, `acceleration`, `slow`, and `advance(dt)` (distance for one tick). |
| `get_life(h)` | `hp`, `invincible`. |
| `get_gun(h)` | `cooldown`, `min`, `max`. |
| `get_reward(h)`, `get_owner(h)` | `points`, `player_id` (or `None` if the entity has none). |
| `lives()` | Every `Life` component. |
| `moving(layer)` | Entities of a layer owning a body and a velocity. |
| `on_layer(layer)` | Every entity of a layer owning a body, moving or not. |
| `guns()` | Entities owning a `Gun` and a body. |
| `game.layer(name)` | Number of a collision layer of `games/rtype/entities.json` (`game.layer("monster")`), compared with `Body.layer`. |

The `Reward` (`points`) and `Owner` (`player_id`) components are bound too.

### Module `game` (rules and state)

| Name | Description |
| --- | --- |
| `player(id)`, `player_of(h)` | Ship of a player (or `None`), player owning a ship. |
| `connected(id)`, `has_players()` | Who is connected. |
| `keys(id)` | Keys held (`KEY_UP`, `KEY_DOWN`, `KEY_LEFT`, `KEY_RIGHT`, `KEY_SHOOT`). |
| `lives(id)`, `kill_player(id)`, `respawn_player(id)` | Lives and respawn. |
| `respawn_timer(id)`, `set_respawn_timer(id, v)` | Seconds before a dead player respawns. |
| `cooldown(id)`, `set_cooldown(id, v)` | Seconds before a player can shoot again. |
| `score(id)`, `add_score(id, points)` | Score. |
| `spawn_mob(x, y)`, `spawn_missile(id, x, y)`, `spawn_enemy_missile(x, y)` | Networked spawns. |
| `spawn_shot(id, name, x, y)` | Any entity of `games/rtype/entities.json` fired by player `id` (a laser, the Force): its handle; its kills give points to `id`. |
| `destroy(h)` | Destroys a networked entity and announces it to the clients. |
| `entity_size(name)` | `(width, height)` of an entity template of `games/rtype/entities.json`. |
| `spawn_monster(name, x, y)` | Spawns a monster of `games/rtype/entities.json` (layer `monster`); `False` for any other name. |
| `entity_name(h)` | Name in `games/rtype/entities.json` of a networked entity (`"Swooper"`), `None` otherwise. |
| `is_game_over()`, `round()`, `restart()` | Game flow. |
| `value(name)`, `set_value(name, v)` | Numbers shared by the scripts of the room (0 if never set). A new level clears them, except the ones named `player...` (the weapons of the players), which only a new game clears. |
| `rule(name)` | A rule the room was opened with (`games/rtype/rules.json`): `game.rule("friendly_fire")`, `game.rule("monster_life")` (in percent). `KeyError` for a rule the file does not have; the module `rules` gives `rules.get(name, default)` and `rules.factor(name)` (a percent as a factor) for a rule a designer may remove. See [game rules](game_rules.md). |
| `say(id, text)` | A chat line to one player (the answers of the cheats). |
| `log(message)` | Writes a line of the server log tagged with the room (`[room 3] wave 2`). Use it instead of `print()`. |
| `MAX_PLAYERS`, `KEY_*` | Constants. |
| `FIELD_WIDTH`, `FIELD_HEIGHT`, `LIVES`, `INVINCIBILITY`, `RESPAWN_DELAY`, `SPAWN_PROTECTION` | The rules of `games/rtype/game.json` (see [game_config](game_config.md)); `LIVES` is the `lives` rule of the room when `rules.json` has one. |

Use `game.destroy(h)` rather than `engine.destroy(h)` for anything the
clients see: only the former sends the destruction message.

## 4. Rules to respect

- References returned by `get_*()` are only valid during the current
  `on_update()`. Never keep them in `self`: ask again on every tick.
- Do not destroy or create entities while you hold a component reference.
  Loop over the entities of `moving()` and read their components one at a time.
- An exception in a script is printed on stderr and disables **that script
  only**; the server keeps running.
- The game constants (wave pause, shoot cooldown...) are at the top of the
  scripts, which are their only copy.

## 5. Expose something new to Python

If a script needs data that does not exist on the Python side, bind it in C++
and rebuild:

- a component: `games/rtype/server/src/scripting/RTypeBindings.cpp`
  (`py::class_<MyComponent>` plus a `get_*()` accessor);
- a rule or a piece of game state: `games/rtype/server/src/scripting/GameBindings.cpp`.

## 6. The client terminal: test a sound, a sprite or a client script

The client has a developer terminal on its standard input: type in the
terminal that started `r-type_client` (from the repository root, so that
`games/rtype/assets/` and `games/rtype/scripts/` are found). The commands only act on **this** client
and only use its own files; nothing is sent to the server.

```text
help                  list the commands
sound <name>          play games/rtype/assets/sounds/<name> once
sprite <name> [x y]   show games/rtype/assets/sprites/<name> at (x, y) for 4 seconds
script <name>         run games/rtype/scripts/client/<name>.py
```

- `<name>` is the file name **without extension** (`sprite r-typesheet42 600 300`).
  A sound name may contain spaces (`sound Flying Battery Zone Act 1`).
- `x` and `y` are in pixels from the top-left corner of the game (1280x720, the `screen` of `games/rtype/visuals.json`)
  (0 0 by default). The sprite is drawn whole, at the scale of the game.
- A sound plays through the music stream, so it replaces the music in progress.
- A name that is not found is reported in the terminal.

The terminal is the `DevConsole` of the engine (`engine/core/console/`): it
reads the lines, runs them at the next tick, lists the commands for `help` and
asks a guard before each one. R-Type registers its commands and its guard in
`games/rtype/client/src/Console/ConsoleSystem.cpp`; another game adds its own
with `console.add("name", "<args>", "what it does", [](Registry &, const std::string &args) { ... })`.

### Who can use it: the `admin` flag

The terminal refuses every command but `help` and `cheat` unless the account the client is logged in
with has `"admin": true` in the database of the server,
`games/rtype/server/src/auth/db/accounts.json`. The flag is written **by hand**
in the file (restart the server to load it): no command and no registration
grants it, and it is kept when the server rewrites the file.

```json
{ "username": "BouBouTreize", "salt": "...", "hash": "...", "banned": false, "admin": true }
```

The server tells the client at login (`AuthResultMsg::admin`). This is a
convenience guard, not a security barrier: a modified client could ignore it,
which is harmless since the commands only touch the files of that client.

### Client scripts

A client script has the same shape as a server one (`create(entity)` returning
an object with `on_update(dt)`) but lives in `games/rtype/scripts/client/`, which the server
never loads. Once started it keeps running until it destroys its own entity:
`engine.destroy(self.entity)`. Its name may only hold letters, digits and `_`.

It can use the module `engine` and the module `client`:

| Name | Description |
| --- | --- |
| `client.show_sprite(name, x, y, seconds=4.0)` | Same as the `sprite` command. |
| `client.play_sound(name)` | Same as the `sound` command. |

See `games/rtype/scripts/client/demo.py`, started with `script demo`. The client must be
built with scripting (`RTYPE_BUILD_SCRIPTING=ON`).
