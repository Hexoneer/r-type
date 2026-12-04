# Doodle Jump

A Doodle Jump made only with the engine: **no C++ at all**. The game is a folder of JSON (the things) and Python
(the systems), run by the engine's `engine-run`. See [docs/game_runner.md](../../docs/game_runner.md) for the
format of `game.json` and for what the scripts can do.

## Build and play

The game has its own binary: [src/main.cpp](src/main.cpp) is three lines that give the folder to the engine.

```sh
cmake -S games/doodlejump -B build-doodle && cmake --build build-doodle -j2
./doodle-jump                       # the binary is put at the root of the repository
```

(With the root CMake of R-Type the same target `doodle-jump` is built by `cmake --build build`.) Without a
binary, the engine's own launcher runs the same folder: `./engine-run games/doodlejump`.

SPACE / ENTER starts and restarts, LEFT / RIGHT (or the A / D keys) move, ESC quits. The best score is kept in
`highscore.json`. `engine-run games/doodlejump --headless --frames 600` runs the game without a window.

## How it is made

The game uses the ECS the way it is meant to be used: **data in components, behavior in systems**.

| File | What it holds |
| --- | --- |
| `game.json` | The window, the asset folders, the controls (action -> keys), **the components of the game with their default fields**, and the Python systems with the phase they run in. |
| `entities.json` | The collision layers (and which of them collide), and the entity templates: which components each one has, and the fields it overrides. A platform is `Platform` + `Breakable`; a guard is `Enemy` + `Patrol` + `Ambient`; the player is `Player` + `Kinematics` + `Gravity` + `Jumper` + `SideControl` + `Wrap`... |
| `scripts/*.py` | One system per file, each with an `update(dt)` that works on every entity with the components it asks for (`ecs.query("Mover", "Transform2D")`). |

Components of the game (declared in `game.json`): `Player`, `World` (scrolls with the camera), `Kinematics`
(speed), `Gravity`, `Jumper`, `SideControl`, `Wrap`, `Spawn`, `OnFall`, `Dying` (added to a player that touched an
enemy), `Platform`, `Breakable`, `Mover`, `Patrol`, `Bob`, `Enemy`, `Item`, `Ambient`, and the settings
components of the singleton entities (`GameState`, `LevelConfig`, `CameraConfig`, `ResolveConfig`, `HudConfig`,
`AmbienceConfig`, `RulesConfig`, `HudText`).

| System | Role |
| --- | --- |
| `rules` | Title -> playing -> dead -> playing, restart, quit key, music. |
| `player_control`, `kinematics` | Keys give a wanted speed; gravity and speed move the entities that have `Kinematics`. |
| `mover`, `patrol`, `bob` | Behaviors of the moving platforms, the guards and the flying monsters. |
| `fall_death` | A player under the screen is dead. |
| `camera` | Scrolls the `World` when the player climbs, removes what left the screen, counts the score. |
| `level` | Builds the world above the player from the templates listed in `LevelConfig`. |
| `ambience` | A sound that goes on while something that makes it is on the screen (the guards growl). |
| `hud` | The score and the messages. |
| `resolve` | (Physics phase) landing and bounces, breakable platforms, enemies (stomp or fall), items. |
| `common` | Small helpers shared by the systems; the state of the game is the `GameState` component, not Python variables. |

## Make it yours (no C++, no rebuild)

- **Tune it**: change a field in an entity of `entities.json` (or a default in `game.json`).
- **New platform**: a template with `Platform` (and `Breakable`, `Mover`...), listed in the `platforms` of `LevelConfig`.
- **New component**: declare it in `game.json` with its default fields, use it in a template, read it in a system.
- **New behavior**: a module with `update(dt)`, listed in `scripts.systems` of `game.json`.
- **Images and sounds**: `assets/sprites/` (the player is `player_round.png` and the monsters `monster_small.png`, small
  versions of `assets/originals/` made by `sh tools/make_assets.sh`, which needs ffmpeg), `assets/sfx/` for the
  effects (`jump`, `fall`, `monster`; the growl is a louder copy of the original), `assets/sounds/` for a music,
  `assets/fonts/` for a font. Everything in `assets/sprites/` is loaded at start: keep the big originals out of it.
