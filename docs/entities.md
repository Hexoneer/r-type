# Entities: stats and look in one file

Every entity of the game (ships, missiles, monsters) is an entry of
`games/rtype/entities.json`, at the root of the repository. The server reads its
`components` (size, speed, life, gun, reward); the client reads its `sprite`
(how to draw it). Adding a monster is editing this file, plus a script if it
moves in its own way: no C++ change, no rebuild.

## 1. An entry

```json
{
  "name": "Swooper",
  "components": {
    "Rigidbody2D": { "w": 66, "h": 50, "layer": "monster" },
    "Velocity": { "speed": 180 },
    "Life": { "hp": 1 },
    "Reward": { "points": 150 }
  },
  "sprite": { "sheet": "r-typesheet8", "x": 0, "y": 6, "w": 33, "h": 25, "frames": 8, "frame_time": 0.08 }
}
```

- `name`: used by the scripts and the levels (`"monsters"` of the waves, `game.spawn_monster`).
- `components`: the server components, declared in
  `games/rtype/server/src/components/ComponentsRegistration.cpp`. `layer` is
  one of the `"layers"` of the file (see below).
- `sprite`: read by the client only (see below). An entry without `sprite` is
  not drawn.

## 2. Collision layers

The top of the file declares the collision layers, and which pairs of them
collide:

```json
"layers": ["player", "missile", "monster", "enemy_missile", "decor", "force", "bonus"],
"collisions": [["missile", "monster"], ["player", "monster"], ["player", "enemy_missile"],
               ["force", "monster"], ["force", "enemy_missile"], ["player", "bonus"]],
```

`force` is the layer of the Force and of the Bits of the ships, `bonus` the one of the items
dropped by the monsters.

- A `Rigidbody2D` gives its entity one of these layers by name; the server
  stops at start on an unknown one.
- `collisions` only says **which** layers touch. **What** a hit does is
  scripted: `games/rtype/scripts/physics/hit_system.py` reads the collisions of each tick.
- The scripts get the number of a layer with `game.layer("monster")`.
- A new layer (`"wall"`) is one more name here, a pair in `collisions` and its
  effect in a script: no C++.

## 3. The sprite

| Field | Default | Meaning |
| --- | --- | --- |
| `sheet` | required | Image of `games/rtype/assets/sprites`, without extension (`r-typesheet8`). |
| `x`, `y`, `w`, `h` | required | First frame in the sheet, in pixels. |
| `frames`, `frame_time` | `1`, `0.1` | Animation: `frames` frames side by side, `step` apart, `frame_time` seconds each. |
| `step` | `w` | Distance between two frames: `x`, `w` (and `y`, `h`) can keep only the drawn part of a wider cell. |
| `row_step`, `rows` | `0`, `1` | A variant per network id: `y + row_step * (id % rows)`. The ships use it for the color of each player. |
| `scale` | `2` | Size on screen: `w * scale` by `h * scale`. Best equal to the `Rigidbody2D`; a sprite of another size is drawn centered on the hitbox. |
| `explosion` | `"small"` | `"none"`, `"small"` or `"big"` when it is destroyed. |
| `fire_sound` | none | Sound of `games/rtype/assets/sounds/sfx` played when it appears (a shot), louder for our own. |
| `ship` | `false` | A player ship: name tag above it, tilt when it moves, shown in the HUD. The tilt expects 5 columns `step` apart: `x` is the level one, the 2 on its right go up, the 2 on its left go down. |

The client checks every sprite at start: a missing field or a wrong value
stops it with the entity named.

### How a monster moves

`ai`, read by `games/rtype/scripts/mob_system.py` (the server components ignore it). Every monster goes left at
its `Velocity`; `move` adds the vertical part:

| `move` | Fields | Movement |
| --- | --- | --- |
| `straight` (default) | | Only left. |
| `wave` | `amplitude` (pixels, 90), `speed` (radians/s, 3) | Waves around the height it appeared at. |
| `chase` | `speed` (pixels/s, 160) | Slides toward the height of the nearest player. |

```json
"ai": { "move": "wave", "amplitude": 60, "speed": 2.0 }
```

### Shots, items and drops

Read by the scripts (`games/rtype/scripts/weapons.py`), next to `components` and `sprite`:

| Field | On | Meaning |
| --- | --- | --- |
| `shot` | a shot of the players | `dy`: pixels up (`-1.0`) or down (`1.0`) for each pixel to the right; `bounce`: the entity it turns into at the top or the bottom of the field (`ReflectUp` <-> `ReflectDown`); `pierce: true`: it goes through the monsters, hitting each once (`Helix`). |
| `bonus` | an item (layer `bonus`) | What touching it gives: `{"laser": "reflect"}` (a laser of `game.json`, and the Force with the first one), `{"bit": 1}` or `{"speed": 1}`. |
| `drop` | a monster | Chance (0 to 1) to leave an item when a player kills it, instead of `game.json` `bonus.drop_chance`. |

```json
{
  "name": "BlueCrystal",
  "components": { "Rigidbody2D": { "w": 32, "h": 28, "layer": "bonus" }, "Velocity": { "speed": 90 } },
  "sprite": { "sheet": "r-typesheet2", "x": 157, "y": 316, "w": 16, "h": 14, "step": 18, "frames": 6, "explosion": "none" },
  "bonus": { "laser": "reflect" }
}
```

An item drifts left at its `Velocity` (with the map); to make it drop, add it to `game.json` `bonus.items`.
An admin can try one at once with the cheat `bonus BlueCrystal`.

## 4. The kind on the network

The server announces an entity with its **kind**: its position in
`games/rtype/entities.json` (protocol, section 7.5 of the RFC). The client finds the
sprite at the same position, so:

- the server and the clients must have the **same** `games/rtype/entities.json`;
- add new entries **at the end**, so that the existing kinds keep their
  number while players update;
- at most 256 entries.

## 5. Add a monster

1. Find its frames in `games/rtype/assets/sprites` (see the grid of a sheet in an image
   viewer) and write its `sprite`.
2. Give it `components`, with the `monster` layer; `Gun` makes it shoot
   (`games/rtype/scripts/enemy_shoot_system.py`).
3. Add it to the `"monsters"` of the waves of a level (`games/rtype/scenes/level1.json`):
   `{ "name": "Crab", "from_wave": 2, "weight": 3 }`.
4. It goes left at its `Velocity`; give it an `ai` to wave or chase. For a
   movement of its own, add a `move` to `games/rtype/scripts/mob_system.py` or write a
   script listed in the `"scripts"` of the level.
5. Restart the server and the client. An admin can try it at once with the
   cheat `spawn Crab 3`.

## 6. Add a boss

1. Give it `"boss": true` (a ship touching it is not destroyed), a big `Life`, a `Gun`, and
   `"ai": { "phases": [...] }` (see `games/rtype/scripts/boss_system.py`).
2. An admin can call it in any level at once with the cheat `boss Battleship`: it comes on the right
   of the field, and once beaten the level goes on.
3. To make it the boss of a level, name it in the `"boss"` of the scene (`games/rtype/scenes/level1.json`).

Bosses of `entities.json` no level uses yet, for the level editor: `Dome`, `Wreck`, `Battleship`.
