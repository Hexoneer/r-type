# R-Type

[![CI](https://github.com/hexoneer/r-type/actions/workflows/ci.yml/badge.svg)](https://github.com/hexoneer/r-type/actions/workflows/ci.yml)

A networked version of the classic horizontal shoot'em up **R-Type**, built on top of our own game engine.
Several players fight the Bydos, each on their own client, connected to a central authoritative server.

## Features

- Multi-threaded, authoritative server (C++20)
- Accounts with registration and login (SHA-256 hashed passwords, session tokens)
- Server gameplay rules scripted in Python ([pybind11](https://github.com/pybind/pybind11)): edit a script, restart the server — no recompilation
- Rules picked for each room: a difficulty (EASY, NORMAL, HARD) or each rule by hand, friendly fire, lives... all in `games/rtype/rules.json` ([guide](docs/game_rules.md))
- Graphical client using [Raylib](https://www.raylib.com/)
- Binary protocol over UDP (networking with [Asio](https://think-async.com/Asio/))
- Decoupled game engine: ECS core, events, plugins, and separate modules (rendering, audio, input, network, physics, scripting)

## Dependencies

### Base dependencies required

- [CMake](https://cmake.org) >= 3.20
- A C++20 compiler (GCC or Clang on Linux, MSVC on Windows)
- [Git](https://git-scm.com) (used by CPM to download the third-party dependencies)
- Internet access on the first configure (dependencies are fetched with [CPM](https://github.com/cpm-cmake/CPM.cmake))

On Linux, everything else is installed for you: `cmake` configure installs the
missing system packages (git, OpenGL/X11 headers for the client, doxygen,
graphviz and python3-venv for the docs, python3-dev for the scripting module) with `apt`, `dnf` or `pacman`, through
`sudo` (the password prompt appears in your terminal). Raylib, Asio and pybind11 are
downloaded automatically. Opt out with `-DRTYPE_INSTALL_SYSTEM_DEPS=OFF`.

### Windows 11

As on Linux, missing programs are installed automatically at configure time,
through [winget](https://learn.microsoft.com/windows/package-manager/winget/),
shipped with Windows 11: git (for CPM), doxygen, Graphviz and Python 3 (for the
docs and the scripting module). UAC elevation dialogs may appear during the
installation. Opt out with
`-DRTYPE_INSTALL_SYSTEM_DEPS=OFF`.

Only Visual Studio must be installed by hand beforehand (it provides the MSVC
C++20 compiler, the Windows SDK and CMake):

- **[Visual Studio 2022](https://visualstudio.microsoft.com/vs/)** (or newer) with the **Desktop development with C++** workload:
  `winget install Microsoft.VisualStudio.2022.Community`

The CMake bundled with Visual Studio is only available inside the developer
prompts, so the recommended setup is a standalone CMake, which works from any
terminal (PowerShell, VS Code, ...):

```
winget install Kitware.CMake
```

Close and reopen the terminal afterwards: already-running sessions keep the
old `PATH` and won't see the new `cmake` command.

Without it, run the CMake commands from the **x64 Native Tools Command Prompt
for VS** (Start menu, "Visual Studio" folder), where the CMake bundled with
Visual Studio is available.

The client needs no extra system packages: Raylib links against `opengl32`
and Asio uses Winsock (`ws2_32`), both shipped with the Windows SDK.

To install the other tools by hand instead of letting CMake do it:

- **[Git for Windows](https://gitforwindows.org/)**: `winget install Git.Git`
- **[Doxygen](https://www.doxygen.nl/)**: `winget install DimitriVanHeesch.Doxygen`
- **[Graphviz](https://graphviz.org/)** (renders the architecture diagrams in the docs site): `winget install Graphviz.Graphviz`
- **[Python 3](https://www.python.org/)** (documentation venv, and the interpreter embedded by the scripting module): `winget install Python.Python.3.13`

## Quickstart

From a fresh clone to a built project and generated documentation.

### Linux

```bash
# 1. One-time: a compiler and CMake (everything else is installed by CMake)
sudo apt install build-essential cmake

# 2. Configure (installs missing system packages, downloads Raylib/Asio via CPM; needs network and sudo)
cmake -S . -B build

# 3. Build the game
cmake --build build -j

# 4. Run the binaries (placed at the repository root)
./r-type_server
./r-type_client

# 5. Generate and serve the documentation site
#    The first run also installs the Python toolchain automatically.
cmake --build build --target serve-docs
```

### Windows

```powershell
# 0. One-time: Visual Studio and a standalone CMake (see Dependencies), then from any terminal:
cmake -S . -B build                          # installs the missing tools via winget; needs network

# Build the game (--config Release: see the Build section)
cmake --build build --config Release -j

# Run the binaries (placed at the repository root)
.\r-type_server.exe
.\r-type_client.exe

# Generate and serve the documentation site (the first run installs the Python toolchain automatically)
cmake --build build --target serve-docs
```
Then open `http://localhost:8000` in a browser: the command rebuilds the
site and keeps serving it until `Ctrl+C`. To only generate the site without
serving it (CI, scripts), use `cmake --build build --target docs` and open
`docs/_build/html/index.html`.

Note: the documentation packages are required at configure time by default.
Skip them with `cmake -S . -B build -DRTYPE_BUILD_DOCS=OFF` if you don't need the docs.

## Build

```bash
cmake -S . -B build
cmake --build build -j                        # Linux
cmake --build build --config Release -j       # Windows (Visual Studio generator)
```

The binaries `r-type_server` and `r-type_client` are placed at the root of the repository.

Why `--config Release` on Windows: the Linux generators (Makefiles/Ninja) are
single-config — the build type is fixed at configure time (`Release` by
default) and one build tree holds one configuration. The Visual Studio
generator is multi-config: one build tree holds every configuration
(Debug, Release, ...) and the type is chosen at *build* time; without
`--config`, MSBuild builds **Debug**. Passing `--config Release` builds the
same thing as the Linux flow, and the same flag applies to `ctest`
(`ctest --test-dir build -C Release`).

Useful options:

| Command | Effect |
|---|---|
| `-DRTYPE_BUILD_CLIENT=OFF` | Build the server only (no Raylib download) |
| `-DRTYPE_BUILD_SERVER=OFF` | Build the client only |
| `-DRTYPE_BUILD_SCRIPTING=OFF` | No embedded Python scripting module (no pybind11 / python3-dev requirement); only valid with `-DRTYPE_BUILD_SERVER=OFF`, the server runs its game rules as Python scripts |
| `-DRTYPE_BUILD_DOCS=OFF` | No documentation toolchain requirement (CI, Docker) |
| `-DRTYPE_INSTALL_SYSTEM_DEPS=OFF` | Don't install system packages automatically (no sudo on Linux, no winget on Windows) |
| `-DCMAKE_BUILD_TYPE=Debug` | Debug build, single-config generators (Linux; default: Release). On Windows pass `--config Debug` to `cmake --build` instead |

Tip: `export CPM_SOURCE_CACHE=$HOME/.cache/CPM` avoids downloading the
dependencies again after each clean build (PowerShell:
`$env:CPM_SOURCE_CACHE = "$env:USERPROFILE\.cache\CPM"`).

To clean:

```bash
cmake --build build --target clean   # remove build outputs only
rm -rf build                         # start from scratch (Linux)
Remove-Item -Recurse -Force build    # start from scratch (Windows PowerShell)
```

To configure interactively on Linux, toggle the options in a terminal UI:

```bash
sudo apt install cmake-curses-gui    # once
ccmake build
```

## Usage

```bash
./r-type_server [-p <port>]          # default port: 4242, opens the Python admin panel (games/rtype/utils/server_gui.py, needs python3-tk)
./r-type_server --cli [-p <port>]    # command line only, no window (--nogui works too; used by itself when there is no display)
./r-type_client [-h <host>] [-p <port>]   # defaults: 127.0.0.1 and 4242
./r-type_server --help                # the options (same for the client)
```

The options go in any order (`./r-type_client -p 4141 -h 10.0.0.2`). The older form without them still works:
`./r-type_server 4141`, `./r-type_client 10.0.0.2 4141`. A wrong option or port stops the binary with its usage
(exit code 84).

With `--cli` (on a remote machine, over SSH, in Docker...), the server is administered by typing in its
terminal; `help` lists the commands:

| Command | Effect |
| --- | --- |
| `stats [username]` | Network stats of the server, or of a connected player. |
| `rooms`, `players` | The open rooms; the players with their room, seat and IP:port. |
| `scores` | The 10 best scores. |
| `kick <username>` | Removes a player from its room. |
| `ban <username>`, `unban <username>` | Refuses an account for good (kicked at once), or accepts it again. |
| `say <message>` | Sends a message to every player. |
| `quit` | Shuts the server down (Ctrl+C too). |

On Windows:

```powershell
.\r-type_server.exe
.\r-type_client.exe
```

Note: on Windows, the first run of `r-type_server.exe` / `r-type_client.exe`
triggers a Windows Defender Firewall prompt (the server listens on UDP port
4242). Allow access on private networks to play on the local network.

By default, the server listens on port `4242` and the client connects to `127.0.0.1:4242`.
Both find the game folder by themselves (`games/rtype` of the source tree, or the folder of the binary in a
release), wherever they are launched from.

The client opens on its menu: create an account or log in, then quick join a room, or open a new one with its level
and its rules. Accounts are stored by the server, passwords salted and hashed with SHA-256.

How the server works (threads, rooms, files, log, VPS): [server guide](docs/server.md).

## Network

The client and the server talk with a custom binary protocol over UDP, RTNP,
specified in the [RFC](docs/RFC_RTYPE_PROTOCOL.txt). The implementation is
explained in the [networking guide](docs/Network.md).

The server is authoritative: a client only sends the keys its player holds, and
the server simulates the game and sends the result back. One server runs up to
32 rooms of 4 players on a single UDP port.

| Protocol | |
|---|---|
| Transport | UDP over IPv4, little-endian, port `4242` by default |
| Packet | 10-byte header + payload, 1200 bytes at most |
| Simulation | 60 ticks per second, `EntityUpdate` sent every 2 ticks (30 Hz) |
| Reliable messages | `EntitySpawn`, `EntityDestroy`, `PlayerLeft`, `LevelChange`, `ChatMessage`: resent after 200 ms without `Ack`, 10 times at most |
| Keep-alive | `Heartbeat` after 500 ms without sending, disconnected after 3 s of silence |
| Refusal reasons | `RoomFull` (0), `InvalidRoom` (1), `ServerFull` (2), `NotAuthenticated` (3), `InvalidLevel` (4) |

### Architecture

Each side keeps the socket on a network thread. The game threads only reach it
through thread-safe queues and `asio::post`, and each room simulates its game
on its own thread.

```mermaid
flowchart LR
    subgraph client["r-type_client"]
        direction TB
        cgame["Game thread<br/>input, interpolation, rendering"]
        cnet["Network thread<br/>NetClient"]
        cgame -- "asio::post" --> cnet
        cnet -- "ThreadSafeQueue" --> cgame
    end

    subgraph server["r-type_server"]
        direction TB
        snet["Network thread<br/>NetServer: seats, timeouts, resends"]
        dispatch["Main thread<br/>RoomsSystem: creates rooms, dispatches events"]
        rooms["One thread per room<br/>Room: game logic, up to 32 rooms"]
        snet -- "ThreadSafeQueue" --> dispatch
        dispatch -- "ThreadSafeQueue" --> rooms
        rooms -- "asio::post" --> snet
    end

    cnet -- "Connect, PlayerInput, Ack, Heartbeat" --> snet
    snet -- "ConnectAck, EntityUpdate, EntitySpawn, EntityDestroy" --> cnet
```

### Message exchange

A session, from the room list to the disconnection. This diagram is section 2 of
the [RFC](docs/RFC_RTYPE_PROTOCOL.txt), with the resend and timeout cases. A
"frame" is one step of the client simulation, 60 per second.

![Sequence diagram of an RTNP session between a client and the server](docs/Doc-RTYPE.png)

## Project layout

```
engine/
  core/        ECS, events, plugins, resources, systems, time
  modules/     audio, input, network, physics, render, scripting, ...
  runner/      engine-run: runs a game made only of JSON and Python
  tests/       tests of the engine (CTest)
games/doodlejump/  a game with no C++: games/rtype/game.json, games/rtype/entities.json, scripts/ (see docs/game_runner.md)
games/rtype/
  client/      graphical client
  server/      game server
  shared/      code shared by client and server (components, protocol)
  scripts/     server gameplay rules (Python), loaded by the scripting module
  tests/       tests of R-Type (CTest)
  assets/ scenes/ ui/ utils/   sprites and sounds, levels, UI screens, tools
  entities.json game.json rules.json visuals.json   the data of the game
cmake/         CPM bootstrap and third-party dependencies
docs/          project documentation
```

## Documentation

- [Documentation conventions](docs/conventions.md)
- [Contributing guide](docs/contributing.md)
- [Documentation generation guide](docs/doxygen.md)
- [Architecture diagrams](docs/architecture.md)
- [Technical and comparative study](docs/technical-study.md)
- [Networking guide](docs/Network.md)
- [Render module guide](docs/render.md) · [Input module guide](docs/input.md)
- [Scenes guide](docs/scenes.md) (menu, levels: their systems, scripts and music)
- [Entities guide](docs/entities.md) (ships, missiles, monsters: stats and sprite, add a monster)
- [Troubleshooting](docs/troubleshoot.md)
- [Bonuses](docs/bonus.md)
- [Network protocol (RFC)](docs/RFC_RTYPE_PROTOCOL.txt)

The documentation is a generated site (Sphinx over Doxygen): written
guides plus the API reference extracted from the sources. The Python
toolchain is installed automatically on first use:

```bash
cmake --build build --target serve-docs   # rebuilds the site, then serves http://localhost:8000 (Ctrl+C to stop)
```

The `serve-docs` command is the normal way to read the documentation: it
regenerates the site and serves it in the browser. A generation-only
`docs` target (no server) is available for CI and scripts:

```bash
cmake --build build --target docs         # output: docs/_build/html/index.html
```

The [network protocol (RFC)](docs/RFC_RTYPE_PROTOCOL.txt) and the
[technical and comparative study](docs/technical-study.md) document the
protocol and the technology choices of the project.

## Authors

- Hugo Sorgues
- Hatim Ouaadi
- Theo Vitte
- Pierre-Alexandre Mondoloni

## License

The code of this project is licensed under the **GNU General Public License
v3.0** — see [LICENSE](LICENSE). You are free to use, study and modify it,
and to redistribute it or your own versions of it, provided your
distribution keeps the same license.

The assets are a different matter, and are **not** covered by this
license: the R-Type sprites and audio files belong to their respective
owners (IREM / Bandai Namco, Sega). No copyright claim is made over them
by this project's authors; they are included for educational purposes
only, as part of a school project. The fonts (Audiowide, Press Start 2P)
are distributed under the SIL Open Font License (see the notice files in
`games/rtype/assets/fonts/`).
