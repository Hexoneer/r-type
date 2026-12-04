# Game rules: difficulty, friendly fire and the rules of a room

The player who opens a room picks its rules: a difficulty (EASY, NORMAL, HARD) that sets every rule at once,
or each rule one by one, as in a "custom night". The rules are data: `games/rtype/rules.json` lists them, the
scripts of the server apply them. Adding a rule needs no C++.

## Pick the rules of a room

From the room screen: **NEW ROOM**, a level, then **GAME RULES**:

- `DIFFICULTY`: one of the presets of `rules.json`. It changes every rule it names.
- Each rule below it: Left / Right changes its value. The difficulty then shows `CUSTOM`, or the preset the
  values match again.
- `START` opens the room. The rules stay picked for the next new room.

The room list shows the difficulty of each room in its `RULES` column (`CUSTOM` for rules picked one by one).
A quick join, or a room joined from the list, plays with the rules of the room: they never change while it is
open. A quick join that opens a room gives it the default rules.

## The rules of the game

| Rule | Values | What it does | Applied by |
| --- | --- | --- | --- |
| `lives` | 1 to 9 | Ships per player and per game | the server (`gamelogic::startLives()`) |
| `friendly_fire` | OFF / ON | The shots of a player hurt the other ships (never its own), without points | `scripts/physics/hit_system.py` |
| `monster_life` | 50% to 300% | HP of each monster (at least 1) | `scripts/rules_system.py` |
| `boss_life` | 50% to 300% | HP of the boss, its life bar counts from them | `scripts/boss_system.py` |
| `monster_count` | 50% to 200% | Monsters of each wave (at least 1) | `scripts/wave_system.py` |
| `enemy_fire` | 0% to 200% | How often the monsters shoot (0%: never) | `scripts/enemy_shoot_system.py` |
| `enemy_shot_speed` | 50% to 200% | Speed of the enemy missiles | `scripts/enemy_shoot_system.py` |
| `bonus_drops` | 0% to 300% | Chance that a monster leaves an item (0%: no item) | `scripts/weapons.py` (`drop`) |

| Difficulty | lives | monster / boss life | monsters | enemy fire | shot speed | bonus drops |
| --- | --- | --- | --- | --- | --- | --- |
| EASY | 5 | 75% | 75% | 50% | 75% | 150% |
| NORMAL | the defaults: 3 | 100% | 100% | 100% | 100% | 100% |
| HARD | 2 | 150% | 125% | 150% | 125% | 75% |

A difficulty leaves out `friendly_fire`: it keeps its value.

## rules.json

```json
{
  "rules": [
    { "name": "lives", "label": "LIVES", "min": 1, "max": 9, "step": 1, "default": 3 },
    { "name": "friendly_fire", "label": "FRIENDLY FIRE", "choices": ["OFF", "ON"], "default": 0 },
    { "name": "monster_life", "label": "MONSTER LIFE", "min": 50, "max": 300, "step": 25, "default": 100, "suffix": "%" }
  ],
  "presets": [
    { "name": "EASY", "values": { "lives": 5, "monster_life": 75 } },
    { "name": "NORMAL", "values": {} }
  ]
}
```

| Field | Meaning |
| --- | --- |
| `name` | What the scripts read: `game.rule("lives")` |
| `label` | Shown on the GAME RULES screen |
| `choices` | A rule picked in a list: its values are 0, 1, 2... (`friendly_fire`: 0 is OFF) |
| `min`, `max`, `step`, `suffix` | A number from `min` to `max` by `step` (0 to 65535), shown with its `suffix` |
| `default` | Its value when nothing else is asked; one of its values |
| `presets` | The difficulties: `values` gives some rules a value, the others keep their default |

The client starts at the preset named `NORMAL` (the defaults without one). At most 16 rules (the screen shows
the first 9) and 16 presets. A wrong file stops the server at start with what is wrong: a default or a preset
value the rule cannot take, a preset naming a rule that does not exist, a rule given twice.

The server and every client must have the **same** `rules.json`: a room's rules travel as one value per rule,
in the order of the file. The server checks every value a client sends: a value the rule cannot take, or a
missing one, becomes its default. Its log tells the rules of each room it opens
(`[room 0] opened, level 1 (level1), rules HARD`), as does the `rooms` command of the admin console.

## Add a rule

1. Add it to `rules.json`, at the end of `rules` (the order is the one of the network).
2. Read it in a script with the module `rules`, which keeps working if a designer removes the rule:

   ```python
   import rules

   speed = base_speed * rules.factor("monster_speed")   # a percent rule as a factor, 1.0 without the rule
   if rules.get("no_bonus", 0):                         # any rule, with its value without the rule
       return
   ```

3. Give it a value in the presets that should change it, restart the server and the clients.

`game.rule(name)` reads it too, and raises a `KeyError` for a rule `rules.json` does not have. On the network:
[RFC](RFC_RTYPE_PROTOCOL.txt), section 7.6 (protocol version 17).
