# Game rules and visuals: games/rtype/game.json and games/rtype/visuals.json

Next to `games/rtype/entities.json` (what each entity is) and `games/rtype/scenes/` (the levels), two files at the root of
the repository hold the rest of what makes R-Type R-Type. Changing them needs no rebuild.

## 1. games/rtype/game.json: the rules (server)

```json
{
  "field": { "width": 1280, "height": 720 },
  "player": {
    "entity": "Player",
    "lives": 3,
    "invincibility": 1.5,
    "respawn_delay": 2.0,
    "spawn_protection": 2.0,
    "start": { "x": 100, "y": 100, "spacing": 100 }
  },
  "missile": "Missile",
  "enemy_missile": "EnemyMissile",
  "default_monster": "TrashMob"
}
```

| Field | Meaning |
| --- | --- |
| `field` | Size of the playing field, in pixels: the ships stay in it, the monsters come from its right. |
| `player.entity` | Entity of `games/rtype/entities.json` of the ships. |
| `player.lives` | Ships a player gets per game, when `games/rtype/rules.json` has no `lives` rule (the room picks it, see [game rules](game_rules.md)). |
| `player.invincibility` | Seconds without damage after a hit. |
| `player.respawn_delay` | Seconds between a death and the next ship. |
| `player.spawn_protection` | Seconds without damage after a respawn. |
| `player.start` | Where the ships start: seat `n` at (`x`, `y + n * spacing`). |
| `missile`, `enemy_missile` | Entities of the shots of the players and of the monsters. |
| `default_monster` | The monster of `game.spawn_mob(x, y)` (scripts). |

A missing field keeps the value above. The server reads the file at start (a wrong value stops it with
the field named) and again for each room. It sits next to `games/rtype/entities.json`, in the folder the server is
launched from.

The scripts read these rules from the `game` module: `game.FIELD_WIDTH`, `game.FIELD_HEIGHT`,
`game.LIVES`, `game.INVINCIBILITY`, `game.RESPAWN_DELAY`, `game.SPAWN_PROTECTION`.

### Weapons and bonuses

Read by the scripts only (`games/rtype/scripts/weapons.py`), so a new laser or a new item needs no rebuild:

```json
"weapons": {
  "shot": { "cooldown": 0.25 },
  "lasers": {
    "reflect": {
      "levels": [
        { "cooldown": 0.25, "shots": ["Missile", "ReflectUp", "ReflectDown"] },
        { "cooldown": 0.16, "shots": ["Missile", "ReflectUp", "ReflectDown"] }
      ]
    },
    "helix": { "levels": [ ... ] }
  }
},
"bonus": {
  "drop_chance": 0.08,
  "items": { "BlueCrystal": 3, "RedCrystal": 3, "BitItem": 2, "SpeedItem": 2 },
  "max_bits": 2, "max_speed": 2, "speed_step": 0.25, "pod_hit_every": 0.25
}
```

| Field | Meaning |
| --- | --- |
| `weapons.shot.cooldown` | Seconds between two missiles, without a laser. |
| `weapons.lasers` | The lasers a crystal gives (its `"bonus": {"laser": "reflect"}` in `entities.json`): one entry per level: seconds between two volleys, and the entities fired together from the front of the ship. |
| `bonus.drop_chance` | Chance (0 to 1) that a monster killed by a player leaves an item; a monster's own `"drop"` in `entities.json` replaces it (the Tank always drops one). A boss never does. |
| `bonus.items` | The items dropped, with their weights (`BlueCrystal` comes 3 times out of 10 here). |
| `bonus.max_bits`, `bonus.max_speed` | How many Bits and speed-ups a ship can have. |
| `bonus.speed_step` | What each speed-up adds to the speed of the ship (0.25: +25 %). |
| `bonus.pod_hit_every` | Seconds between two hits of the Force or of a Bit on a monster it touches. |

As in R-Type, the first crystal brings the **Force** (in front of the ship: it blocks the enemy missiles,
hurts the monsters it touches and fires a missile with the ship) with the laser of its color; a crystal
of the same color levels the laser up, one of the other color changes the laser at the same level. The
**Bits** float above and below the ship and block shots too. A ship loses everything when it dies, and
keeps it from a level to the next.

## 2. games/rtype/visuals.json: what the client draws around the entities

The look of each entity is its `sprite` in `games/rtype/entities.json`; the HUD shows the ships with the sprite of the
first entity marked `"ship": true`. `games/rtype/visuals.json` holds the rest:

| Field | Meaning |
| --- | --- |
| `screen` | `width` and `height` of the game in pixels (1280 x 720 by default): the window opens at this size (then the renderer scales it), the HUD and the stars are laid out on it. Should match the `field` of `games/rtype/game.json`. |
| `font` | Font of the HUD, of the chat and of the name tags (`games/rtype/assets/fonts`, without extension). |
| `colors` | `[r, g, b]`: `self` (our score and name), `other` (the other players), `game_over`, `paused`, `boss` (life bar of the boss), `frame` (its frame). |
| `explosions` | `layer` (draw order, above the entities at 1), then `small` and `big`: `sheet`, `frames` (`[x, y, w, h]` each, played once), `frame_time`, `scale`, `sound` (`games/rtype/assets/sounds/sfx`) and its `volume`. An entity picks one with its `"explosion"` in `games/rtype/entities.json`. |
| `shots` | `own_volume` and `other_volume`: the `fire_sound` of a shot, louder for our own. |
| `name_tags` | `size`, `layer` and `alpha` of the name above each ship, and the `gap` in pixels between the name and its ship. |
| `hud` | The block of each player at the top: `x`, `y` of the first one (the 4 share the width of the screen, minus `block_margin` each), `ship_scale`, `lives_x` and `score_x` from the left of the block, `text_y`, `text_size`, `score_digits` (padded with zeros), `out_alpha` (the ship of a player with no life left). `game_over` and `paused`: their `text`, `size`, `y` from the middle of the screen and the `dim` (0 to 255) over the game; `paused` also `by_text`, `by_size`, `by_y` for the names of who paused. `boss_bar`: its `text`, `text_size`, `text_gap` (from the text to the bar), `w`, `h`, `bottom` (its top, from the bottom of the screen) and `border`. |
| `chat` | The chat box: `x`, `w`, `padding`, `text_size`, `row_h`, `max_rows` shown at once, the input line (`input_y`, `input_h`), `show_time` and `fade_time` of the rows after a new line, `box_alpha` and `input_alpha`. |
| `ship_tilt` | How the ships tilt as they move up and down: `move_threshold` (pixels per frame below which a ship is still), `hold_time` (seconds the tilt stays when the moves stop) and `full_tilt_time` (seconds from level to fully tilted). |
| `starfield` | `layer` (under the stage maps at 0) and its `layers`: `count` stars of `size` pixels going left at `speed` pixels/s, in the gray `shade`. |

Only `explosions` is required: every other field keeps its default. The client reads the file at start
and stops with the field named on a wrong value.
