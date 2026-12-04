# Scenes: menus and levels as data

A scene is one state of the game: the menu, a level. Each one is a JSON file of
`games/rtype/scenes/` that says which systems run while it is the current one, and holds
the data of the game for it (its music, its scripts, its waves). Adding a level
is writing a file: no C++ change, no rebuild.

## 1. Overview

| Piece | Where | Role |
| --- | --- | --- |
| `Scene` | `engine/core/system/Scene.hpp` | A scene file read: `name`, `systems`, and the whole file in `data`. |
| `SceneManager` | same | Owns the scenes, changes the current one, calls the game on `onEnter` / `onExit`. |
| `Scheduler::addSceneSystem` | `engine/core/system/Scheduler.hpp` | Registers a system under a name: it only runs in the scenes listing that name. |
| `GameScenes` | `games/rtype/client/src/Scene/` | The client scenes: menu, then the level of the room from joining it to leaving it. Plays their `music`. |
| `RoomsSystem` / `Room` | `games/rtype/server/src/GameLogic/` | The server reads every level at start; each room runs the `scripts` of its level. |
| `games/rtype/scenes/levels.json` | read by both | The level list: `{"scenes": [...]}`, the level number is the position in it. |

## 2. The scene file

```json
{
  "name": "level1",
  "title": "LEVEL 1",
  "systems": ["Interpolation", "NameTag", "ShipTilt"],
  "music": "Flying Battery Zone Act 1",
  "boss_music": "Boss 1",
  "scripts": {
    "logic": ["game_state", "mob_system", "wave_system"],
    "physics": ["hit_system"]
  },
  "waves": { "pause": 3.0, "...": "..." }
}
```

| Field | Read by | Meaning |
| --- | --- | --- |
| `name` | engine | Name of the scene, required and not empty. |
| `systems` | engine | Scene systems that run in this scene (may be empty). Required. |
| `title` | client | Name of a level in the menus (level screen, room list, pause). Optional, the `name` by default; keep it short. |
| `music` | client | Music played when the scene starts (a file of `games/rtype/assets/sounds`, without extension). Optional. |
| `boss_music` | client | Music played in a loop while the boss of the level is on the screen (its life bar is shown), instead of `music`. Once the boss is beaten, silence until the next level; after a game over, `music` again. Optional: without it (or without its file, a warning at start), `music` goes on. |
| `scripts` | server | Python systems of a room: `logic` ones from `games/rtype/scripts/`, `physics` ones from `games/rtype/scripts/physics/`, run in this order. |
| `waves` | `games/rtype/scripts/wave_system.py` | The waves of the level (see the comments of the script). |
| `stage` | `games/rtype/scripts/stage_system.py` | The map that scrolls behind the level and its walls (see below). |
| `boss` | `games/rtype/scripts/boss_system.py` | The boss that comes at the end of the map (see below). |

Every field other than `name` and `systems` belongs to the game: the engine
keeps it in `Scene::data` and the game reads what it needs.

### The map of a level

```json
"stage": { "entity": "Stage1", "speed": 90, "walls": "scenes/walls/rtype-stage1.json", "scale": 3, "start": 0 }
```

- `entity`: an entity of `games/rtype/entities.json` whose sprite is the map (`games/rtype/assets/sprites/stages/`), on the
  layer `decor` (it collides with nothing) and the sprite `layer` 0 (over the stars, under the rest).
  The server moves it: the clients see it like any entity.
- `speed`: pixels per second. The map goes left until its last screen, which stays.
- `walls`: rectangles of the map, in map pixels, enlarged by `scale` (3: the 240 pixels of a map
  fill the 720 of the field). A ship touching one loses a life (unless invincible), a shot is
  destroyed; the monsters fly through.
- `start`: where the left of the map starts (0 by default). A map with walls where the ships appear
  starts at 1280 and comes in from the right.

The walls are made from the maps by `games/rtype/utils/stage_walls.py`: what is opaque is a wall, the colors of
a drawn background listed in `games/rtype/utils/stage_walls.json` are not. After changing a map or that list:

```sh
python3 games/rtype/utils/stage_walls.py --all
python3 games/rtype/utils/stage_walls.py games/rtype/assets/sprites/stages/rtype-stage1.png /tmp/w.json --preview /tmp/w.png   # check one
```

### The boss of a level

```json
"boss": { "entity": "Dobkeratops", "y": 60, "amplitude": 40, "speed": 0.6,
          "minions": "Darter", "minion_every": 5.0 }
```

When the map reaches its last screen (`stage_system` sets the room value `stage_end`), no new wave
starts; once the last monsters are gone the boss comes at the right of the field (its life bar
shows up at the bottom of the screen). `entity` is an entry of `games/rtype/entities.json` with `"boss": true` (a ship touching it does not destroy
it) and no `Velocity` (the monsters' scroll does not move it). It moves up and down around `y`
(`amplitude` pixels, `speed` radians/s), shoots with its `Gun` and sends a `minions` monster every
`minion_every` seconds (`x`, `y`: where it comes, by default at the right, centered). Its life goes to
the clients in the GameStatus (`game.set_boss_life`): a bar at the bottom of the screen. Beaten:
a few seconds later, `game.level_done()`: the room goes on with the next level of `games/rtype/scenes/levels.json`
(its scripts, its map), the ships back at their start with their lives and scores; the clients get a
LevelChange. After the last level the game is won: every player is sent back to the rooms.

The scripts of a room share numbers with `game.value(name)` / `game.set_value(name, v)`: the Python
modules are shared by every room, so a module variable would mix the levels of two rooms.

## 3. Scene systems

Most systems run in every scene (rendering, input, sound, network): they are
added with `Scheduler::add`. A system that only makes sense in some scenes is
added with a name, at its usual place (the order of the systems in a phase is
the order of registration):

```cpp
scheduler.addSceneSystem<ShipTiltSystem>("ShipTilt", Phase::Logic);
```

It then runs only while the current scene lists `"ShipTilt"` in `systems`.
The client names `Interpolation`, `NameTag` and `ShipTilt`: the menu lists none,
the level all three.

## 4. Errors are found at start

- Client: the scene files are read once every scene system is registered. A
  missing field or an unknown system name stops the client with the file and
  the name (`scene "level1": unknown system "ShipTlit"`).
- Server: the level scene is read when it starts. A script without its file
  stops it (`scene "level1": no script games/rtype/scripts/wave_sytem.py`), instead of a
  room failing when it opens.

## 5. Add a level

1. Copy `games/rtype/scenes/level2.json` to `games/rtype/scenes/level3.json` and change its `name` and
   its `title`.
2. Change its `music`, its `waves`, or its `scripts` (a level can have its own,
   for example a `boss_system`).
3. Add it at the end of `games/rtype/scenes/levels.json`: its position is its number (from
   0), the one the protocol carries. Do not reorder the list while a server
   runs, and give the same list to the server and the clients.
4. Restart the server: it reads and checks every level. NEW ROOM now offers
   the level; QUICK JOIN still opens new rooms with the first one.

At most `MAX_LEVELS` (16) levels.

## 6. Use scenes in another game

The engine part knows nothing of R-Type:

```cpp
SceneManager scenes(scheduler);
scenes.onEnter([&audio](const Scene &scene, Registry &) {
    if (scene.data.contains("music"))
        audio.playMusic(scene.data["music"].get<std::string>());
});
scenes.load("games/rtype/scenes/menu.json");    // after the scene systems are registered
scenes.load("games/rtype/scenes/level1.json");
scenes.change("menu", registry);
```
