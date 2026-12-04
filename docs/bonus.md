# Project bonuses

This page lists the work done beyond the base requirements of the subject, with where to find it.

## Engine

### A custom ECS designed for networking

- Generation-based entity handles: a reference to a destroyed entity is rejected instead of pointing at the next
  entity created in its slot.
- Server-imposed entity ids (`Registry::createEntityWithId`): the id the server gives an entity is its slot on
  every client, the base of the replication ([technical study](technical-study.md), 4.1).

### A deterministic simulation loop

A fixed 60 Hz timestep with an accumulator, render interpolation and protection against the "death spiral" after
long stalls, instead of a naive `update(dt)` per frame.

### Modules, scenes and a second game

- One module per library (core, network, physics, render, audio, input, ui, scripting), linked per target.
- Scenes list the systems they run and the scripts of the server; a UI module draws every menu from JSON
  ([ui](ui.md)).
- **Doodle Jump** (`games/doodlejump`) is a second game made only of JSON and Python, run by `engine-run`: the
  engine is not tied to R-Type ([game runner](game_runner.md)).

## Content and tools for game designers

- **Every rule of the game is data**: the monsters, bosses, weapons, items and levels are JSON, their behaviors are
  Python scripts embedded with pybind11. Changing the game needs no rebuild ([game designer](game_designer.md),
  [scripting](scripting.md)).
- **8 levels, 9 bosses, about thirty kinds of monsters**: maps with walls extracted from their image
  (`utils/stage_walls.py`), boss phases, snakes, turrets, walkers on the ground and the ceiling.
- **The Force, Bits and two lasers** with levels, given by crystals, as in R-Type ([game config](game_config.md)).
- **Rules picked for each room**: a difficulty (EASY, NORMAL, HARD) or each rule by hand: lives, friendly fire,
  monster and boss life, monsters per wave, enemy fire, bonus drops ([game rules](game_rules.md)).
- **Admin cheats** in the chat of a game (`/cheat spawn`, `boss`, `bonus`, `god`...), to test content quickly.
- **F3**: the profiler of the systems and the hitboxes and walls as the server sees them.

## Network

- Reliable messages over UDP (sequence, `Ack`, resends), duplicate and late packet filtering, a periodic resync
  of the world (`WorldSync`), a packet limit per client ([RFC](RFC_RTYPE_PROTOCOL.txt)).
- Client-side interpolation between snapshots, with bounded extrapolation.
- **Accounts**: registration and login, salted and hashed passwords, session tokens, bans, admins.
- **Scoreboard** of the best scores, **settings saved per account** (volumes, display, keys).
- **Text chat and voice chat** (Opus, push-to-talk) in a room.
- **Admin console and panel** on the server: rooms, players, network stats, kick, ban, messages
  ([server](server.md)).

## Accessibility

Remappable keys, gamepad support, color blind modes (protanopia, deuteranopia, tritanopia), volumes per channel
([accessibility](accessibility.md)).

## Linux and Windows

The server and the client build and run on Linux and Windows (MSVC), and play together. The
[releases](https://github.com/hexoneer/r-type/releases) hold ready-to-run archives
for both; the Windows one embeds Python and the Visual C++ runtime.

## Developer ergonomics

- Missing system tools installed at configure time (apt, dnf, pacman, winget).
- `ccmake` to toggle the build options in a terminal interface.
- `compile_commands.json` exported for clangd and IDEs; the binaries placed at the repository root for every
  generator, MSVC included.
- About forty test programs run by CTest, and this documentation site (Sphinx over Doxygen).
