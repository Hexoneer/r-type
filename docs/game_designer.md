# Game designer guide: new content without C++

Everything that makes the game, its monsters, bosses, weapons, items and levels, is data in
`games/rtype/`: JSON files, and Python scripts for the behaviors. Adding content needs **no C++ and no
rebuild**: edit the files, then restart the server and the clients. This guide builds one complete
example, a ninth level "Scrapyard" with a new monster, a new laser and a boss. Each step can be
tried on its own.

| File | What it holds | Read by |
| --- | --- | --- |
| `games/rtype/entities.json` | Every entity: its stats (`components`), its look (`sprite`), its behavior (`ai`, `shot`, `bonus`, `drop`) | server and clients |
| `games/rtype/game.json` | The rules: lives, field, the lasers and their levels, the items monsters drop | server |
| `games/rtype/rules.json` | The rules a player picks for a new room: difficulty, friendly fire, lives... ([game rules](game_rules.md)) | server and clients |
| `games/rtype/scenes/levelN.json` | A level: its map, its waves, its boss, its musics, its scripts | server and clients |
| `games/rtype/scenes/levels.json` | The levels, in their order | server and clients |
| `games/rtype/assets/` | Sprites (`sprites/`), musics (`sounds/`), sound effects (`sounds/sfx/`) | clients |
| `games/rtype/scripts/` | The game rules in Python (moves, shots, waves, boss, weapons) | server |

The server and every client must have the **same** `entities.json` and `levels.json`: an entity is sent
over the network by its position in `entities.json`, a level by its position in `levels.json`. Add
entries **at the end** of both lists.

## 0. Tools to test quickly

- **An admin account**: in `games/rtype/server/src/auth/db/accounts.json`, add `"admin": true` to your
  account by hand, then restart the server (see [scripting](scripting.md), "Who can use it").
- **The client terminal**: type in the terminal that started `r-type_client`.
  - `sprite r-typesheet7 600 300` shows a sprite sheet in the game for 4 seconds: the place to read the
    position and size of the frames (an image viewer that shows the pixel under the mouse helps).
  - In a room, `cheat <command>` runs a cheat on the server (an admin account only): `cheat spawn
    Scrapper 3`, `cheat bonus GreenCrystal`, `cheat boss Wreck`, `cheat god`, `cheat killall`, `cheat`
    alone for the list.
- **F3** in game shows the hitboxes the server uses, to check a `Rigidbody2D` against its sprite.
- **Errors are found at start**: a wrong field, an unknown entity, a missing script stops the server
  or the client with the file and the name at fault, before any game.

## 1. A monster

Add an entry at the end of `entities.json`:

```json
{
  "name": "Scrapper",
  "components": {
    "Rigidbody2D": { "w": 64, "h": 64, "layer": "monster" },
    "Velocity": { "speed": 160 },
    "Life": { "hp": 2 },
    "Gun": { "cooldown": 1.0, "min": 1.0, "max": 2.0 },
    "Reward": { "points": 250 }
  },
  "sprite": { "sheet": "r-typesheet7", "x": 1, "y": 34, "w": 32, "h": 32, "step": 33.2, "frames": 3, "frame_time": 0.12 },
  "ai": { "move": "zigzag", "speed": 200, "shot": { "pattern": "spread", "count": 3, "angle": 40 } }
}
```

- `components`: its hitbox (on the `monster` layer), its speed to the left, its life, how often it shoots
  (`Gun`: a random delay between `min` and `max` seconds) and the points it gives. Without `Gun` it
  never shoots.
- `sprite`: the first frame in the sheet (`x`, `y`, `w`, `h`), `frames` frames `step` pixels apart, drawn
  twice as big by default (`scale` 2): keep the `Rigidbody2D` at `w * scale` by `h * scale`.
- `ai.move`: `straight` (default), `wave`, `chase`, `zigzag`, `dive`, `ground` (walks on the floor or,
  with `"side": "ceiling"`, hangs from the top) or `snake`. Their fields: [entities](entities.md) and the
  top of `games/rtype/scripts/mob_system.py`.
- `ai.shot`: `straight`, `aimed`, `spread` (`count`, `angle`), `ring` (`count`) or `burst` (`count`,
  `interval`): the top of `games/rtype/scripts/patterns.py`.
- `drop` (optional): chance, from 0 to 1, that it leaves an item when killed (the Tank: `1.0`).

**Try it**: restart the server and the client, join a room, then `cheat spawn Scrapper 3`.

## 2. A laser and the item that gives it

A laser is a list of shots fired together, per level, in `game.json`; an item is an entity whose
`bonus` names it. Here a "wide" laser that fires the helix and the two reflect diagonals:

```json
"weapons": {
  "lasers": {
    "reflect": { ... },
    "helix": { ... },
    "wide": {
      "levels": [
        { "cooldown": 0.3, "shots": ["Helix", "ReflectUp", "ReflectDown"] }
      ]
    }
  }
},
"bonus": {
  "items": { "BlueCrystal": 3, "RedCrystal": 3, "BitItem": 2, "SpeedItem": 2, "GreenCrystal": 2 }
}
```

and in `entities.json`:

```json
{
  "name": "GreenCrystal",
  "components": {
    "Rigidbody2D": { "w": 28, "h": 28, "layer": "bonus" },
    "Velocity": { "speed": 90 }
  },
  "sprite": { "sheet": "r-typesheet2", "x": 198, "y": 217, "w": 14, "h": 14, "explosion": "none" },
  "bonus": { "laser": "wide" }
}
```

- The `shots` are entities of `entities.json` on the `missile` layer: `Missile`, `ReflectUp`,
  `ReflectDown`, `Helix`, or new ones. A shot's `"shot"` field gives its flight: `dy` (going up or down),
  `bounce` (the shot it turns into at the edges of the field), `pierce` (through the monsters).
- One entry in `levels` per level of the laser: picking the same crystal again goes to the next one.
- `bonus.items` lists what the monsters drop, with weights: GreenCrystal now comes 2 times out of 12.
- An item can also give `{"bit": 1}` or `{"speed": 1}`. The rules of the Force, the levels and the
  limits: [game_config](game_config.md), "Weapons and bonuses".

**Try it**: `cheat bonus GreenCrystal`, then shoot.

## 3. A boss

A boss is an entity with `"boss": true` (a ship touching it is not destroyed), a big `Life`, a `Gun`, no
`Velocity`, and phases that change its attacks as it loses life. `Dome`, `Wreck` and `Battleship` are
ready in `entities.json` and used by no level yet. The phases of Wreck:

```json
"ai": { "phases": [
    { "from": 100, "shot": { "pattern": "spread", "count": 3, "angle": 30, "aim": false } },
    { "from": 50, "shot": { "pattern": "burst", "count": 4, "interval": 0.12 }, "amplitude": 150, "speed": 1.0,
      "enter_shot": { "pattern": "ring", "count": 10 }, "invincible": 1.0 },
    { "from": 20, "shot": { "pattern": "ring", "count": 16 }, "cooldown": [0.6, 0.9],
      "dash": { "every": 4.0, "distance": 500, "speed": 1000 }, "invincible": 1.0 }
] }
```

- A phase starts at `from` percent of the life left. It may change the shot, the shooting delay
  (`cooldown`), how far and how fast the boss moves up and down (`amplitude`, `speed`), add a charge
  (`dash`), fire once when it starts (`enter_shot`) and be invincible for a moment (`invincible`).
- A big or odd-shaped boss can list `hitboxes` in its `Rigidbody2D`: boxes inside it that are its real
  shape (Battleship, Dobkeratops). Check them with F3.

**Try it**: `cheat boss Wreck` calls it at once, in any level; beaten, the level goes on.

## 4. The level

Copy `games/rtype/scenes/level1.json` to `games/rtype/scenes/level9.json` and change:

```json
{
  "name": "level9",
  "title": "LEVEL 9 - SCRAPYARD",
  "boss": { "entity": "Wreck", "minions": "Scrapper", "minion_every": 4.0 },
  "music": "Level 2",
  "boss_music": "Final Boss",
  "waves": {
    "pause": 3.0,
    "first_count": 3, "count_step": 2, "max_count": 15,
    "first_interval": 1.5, "interval_step": 0.1, "min_interval": 0.4,
    "monsters": [
      { "name": "Scrapper", "from_wave": 1, "weight": 4 },
      { "name": "Strider", "from_wave": 1, "weight": 2 },
      { "name": "Turret", "from_wave": 2, "weight": 2 }
    ]
  }
}
```

(keep `systems`, `stage` and `scripts` as in level 1). Then add it at the end of
`games/rtype/scenes/levels.json`:

```json
{ "scenes": ["scenes/level1.json", "...", "scenes/level8.json", "scenes/level9.json"] }
```

- `name` identifies the scene, `title` is shown in the level list of NEW ROOM.
- `waves`: wave `n` sends `first_count + count_step * (n - 1)` monsters (at most `max_count`), one every
  `first_interval - interval_step * (n - 1)` seconds (at least `min_interval`), then waits `pause`
  seconds once they are all gone. Each monster is picked at random among those whose `from_wave` is
  reached, by `weight`.
- `boss`: when the map reaches its end, no new wave starts, and once the last monsters are gone the boss
  comes; `minions` is a monster it sends every `minion_every` seconds, `y`, `amplitude` and `speed` place
  and move it (all optional).
- `music` plays during the level, `boss_music` while the boss is there: files of
  `games/rtype/assets/sounds` without extension. Credit a new file in `games/rtype/assets/sounds/CREDITS.md`.
- `scripts`: the Python systems of the level. A level can list its own script, for a rule of its own
  ([scripting](scripting.md)).
- At most 16 levels. Beating the boss of level 8 now leads to level 9; after the last level the game is won.

**Try it**: restart the server (it prints `level 9: "level9"`) and the clients: NEW ROOM offers LEVEL 9.

## 5. A new map

The map scrolling behind a level is an entity on the `decor` layer whose sprite is a picture of
`games/rtype/assets/sprites/stages/`, and its walls a JSON file made from that picture:

```json
"stage": { "entity": "Stage1", "speed": 90, "walls": "scenes/walls/rtype-stage1.json", "scale": 3 }
```

1. Put the map in `games/rtype/assets/sprites/stages/` (240 pixels high: `scale` 3 fills the field).
2. Add its entity, like `Stage1` in `entities.json` (`Rigidbody2D` and `sprite` at the size of the map
   times `scale`, `"layer": 0` in the sprite to draw it under everything).
3. Make its walls: what is opaque in the picture is a wall.

   ```sh
   python3 games/rtype/utils/stage_walls.py games/rtype/assets/sprites/stages/my-map.png \
       games/rtype/scenes/walls/my-map.json --preview /tmp/walls.png   # look at the preview
   ```

   A map with a drawn background lists its colors in `games/rtype/utils/stage_walls.json` (see the top of
   `stage_walls.py`).
4. Name the entity and the walls in the `stage` of the level. More: [scenes](scenes.md), "The map of a level".

## 6. Before sharing it

- The server and every client get the same `entities.json`, `levels.json`, `rules.json` and level files.
- Restart the server: it reads and checks every level at start. Start a client: it checks every sprite.
- Play the level once with F3 to check the hitboxes, and use the cheats to reach the boss.

## 7. What is data, what is C++

Everything a game designer tunes is in a JSON file or a Python script; the C++ only runs them.

| Part of the game | Where it is |
| --- | --- |
| Monsters: stats, hitbox, look, moves and shots | `entities.json` (`components`, `sprite`, `ai`), `scripts/mob_system.py`, `scripts/enemy_shoot_system.py`, `scripts/patterns.py` |
| Bosses: phases, attacks, minions | `entities.json` (`boss`, `ai.phases`), the `boss` of each level, `scripts/boss_system.py` |
| Levels: map, walls, waves, musics, scripts | `scenes/levelN.json`, `scenes/levels.json`, `scenes/walls/`, `scripts/stage_system.py`, `scripts/wave_system.py` |
| Weapons, the Force, the Bits, the items | `game.json` (`weapons`, `bonus`), `entities.json` (`shot`, `bonus`, `drop`), `scripts/weapons.py`, `scripts/bonus_system.py`, `scripts/shoot_system.py` |
| What a hit does (damage, points, pickups, friendly fire) | `entities.json` (`collisions`, `Life`, `Reward`), `scripts/physics/hit_system.py` |
| Lives, respawn, start of the ships, field | `game.json` (`player`, `field`), `scripts/game_state.py`, `scripts/player_system.py` |
| Rules of a room, difficulties | `rules.json`, `scripts/rules_system.py`, read with `game.rule()` |
| Cheats of the admins | `scripts/cheats.py` |
| HUD, chat box, name tags, explosions, stars, tilt of the ships | `visuals.json` |
| Menus and their screens | `ui/*.json`, `ui/theme.json` |
| Musics and sounds | the scene files (`music`, `boss_music`), `entities.json` (`fire_sound`, `explosion`), `visuals.json` |

What stays in C++ is the engine and what the network needs to stay safe: the ECS, the collision detection, the
rendering, the sound, the inputs, the protocol and its checks, the accounts and the rooms. A rule of the game
never needs a rebuild.
