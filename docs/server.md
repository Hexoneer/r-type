# The game server: how it runs and how to operate it

`r-type_server` is the authoritative server of R-Type: the clients only send the keys their players hold, the
server simulates every room and sends the result back. One server runs up to 32 rooms of 4 players on a single
UDP port. This page explains how it is built (threads, rooms, data) and how to run and administer it. The bytes
on the wire are in the [RFC](RFC_RTYPE_PROTOCOL.txt), the code of the network layer in [Network.md](Network.md).

## 1. Run it

```sh
./r-type_server [-p <port>]          # opens the admin panel (utils/server_gui.py, needs Python 3 with tkinter)
./r-type_server --cli [-p <port>]    # terminal only (--nogui works too): over SSH, on a VPS, in Docker
./r-type_server --help
```

- The default port is **4242** (UDP). Open it in the firewall to play over the network.
- Without a display (Linux without `DISPLAY` / `WAYLAND_DISPLAY`), or when the panel cannot start, the server runs
  in the terminal as with `--cli`.
- The server finds its game folder by itself: the current folder if it holds an `entities.json`, else the folder
  in `RTYPE_DIR`, else the folder of the binary (a release), else `games/rtype` of the source tree it was built from.
- A wrong file (an unknown entity in a level, a missing script, a wrong rule) stops the server at start, with the
  file and the field at fault, before any player connects.

## 2. What runs inside

```{graphviz}
:align: center
:caption: Threads of r-type_server and what goes between them

digraph server {
    rankdir = LR;
    compound = true;
    node [shape = box, style = rounded];

    clients [label = "Clients\n(UDP)", shape = box3d];

    subgraph cluster_net {
        label = "Network thread (asio::io_context)";
        net [label = "NetServer\none UDP socket"];
        sessions [label = "Rooms -> seats\nsessions: sequence, acks,\nresends, 3 s timeout,\n215 packets/s per client"];
        auth [label = "Login tokens (30 s)\nAccountStore: accounts.json"];
        timers [label = "Timers: resend 100 ms,\ntimeouts 500 ms,\nstats 1 s -> net_stats.csv"];
        net -> sessions [arrowhead = none];
        net -> auth [arrowhead = none];
        net -> timers [arrowhead = none];
    }

    queue [label = "ThreadSafeQueue<NetEvent>\nConnected / Disconnected /\nMessage / RoomClosed", shape = cylinder];

    subgraph cluster_main {
        label = "Main thread";
        rooms [label = "RoomsSystem\nreads levels.json, rules.json\ndispatch() of the events"];
    }

    subgraph cluster_rooms {
        label = "One thread per room";
        room0 [label = "Room 0\nEngine + gamelogic\nPython scripts"];
        room1 [label = "Room 1"];
        roomk [label = "Room k"];
    }

    subgraph cluster_console {
        label = "Admin console thread";
        console [label = "AdminConsole\nstdin commands"];
    }

    clients -> net [dir = both, label = "UDP"];
    net -> queue [label = "poll()"];
    queue -> rooms;
    rooms -> room0 [label = "push(event)\nopens / closes"];
    rooms -> room1;
    rooms -> roomk;
    room0 -> net [label = "send, broadcast,\nsubmitScore, setRoomLevel,\nfinishRoom"];
    room1 -> net;
    roomk -> net;
    console -> net [label = "commands"];
    console -> rooms [label = "stop"];
}
```

| Thread | Owns | Talks to the others through |
| --- | --- | --- |
| Network (Asio) | the socket, the sessions, the logins, the account database, the timers | `ThreadSafeQueue<NetEvent>` to the main thread; the others post work to it (`asio::post`) |
| Main | the `RoomsSystem`: the levels and rules read at start, the open rooms | the events of the queue, pushed into the inbox of each room |
| One per room | its own `Engine` (registry, scheduler), its `gamelogic` and its Python scripts | its inbox (events in), the `NetServer` (packets out, posted to the network thread) |
| Admin console | reads the commands typed on stdin | the `NetServer` (posted), the `RoomsSystem` (stop) |

A room never touches the socket nor another room: everything a room sends is posted to the network thread, so the
rooms play in parallel without locks around the game state.

### The life of a room

1. A `Connect` asks for a room id (or `ANY_ROOM`), a level and, for a new room, its rules ([game rules](game_rules.md)).
   The network thread checks the login token, finds a seat (or opens the room with the smallest free id), answers
   with a `ConnectAck` and queues a `Connected` event.
2. The main thread sees the event of a room it does not have: it builds the `Room`, which loads the scripts of the
   level scene (`scripts` of `scenes/levelN.json`) and starts its thread. The rules of the room are given to
   its `gamelogic`, the scripts read them with `game.rule()`.
3. Each tick (60 per second), the room applies the inputs of its inbox, runs its systems (the Python scripts
   in `Phase::Logic`, the collisions and `hit_system` in `Phase::Physics`), and sends the world 30 times per
   second. While a player has the pause open, the rules of the room stop.
4. The boss beaten, the room goes on with the next level (`LevelChange`); after the last one, the game is won and
   the players go back to the menus.
5. The last player gone (left, timed out, kicked), the network thread queues `RoomClosed`: the room is destroyed,
   the scores of its players are saved, its id can be opened again.

## 3. Files

| File | Read / written | What |
| --- | --- | --- |
| `entities.json`, `game.json`, `rules.json` | read at start (and by each room) | the entities, the rules of the game, the rules a room can pick |
| `scenes/levels.json`, `scenes/levelN.json`, `scenes/walls/` | read at start | the levels, in their order |
| `scripts/*.py`, `scripts/physics/*.py` | imported by each room | the rules of the game in Python ([scripting](scripting.md)) |
| the account database | read at start, written on each change | accounts: salt and SHA-256 hash of the password, banned, admin, best score, settings. In the source tree: `games/rtype/server/src/auth/db/accounts.json` (not committed); in a release: `accounts.json` next to the server (set with `-DRTYPE_ACCOUNTS_FILE`) |
| `utils/net_stats.csv` | written every second | the traffic of the server (packets and bytes in and out), for the profiling |

The account database is written to a `.tmp` file, then renamed over the old one: a crash while saving never leaves
a half-written file. Save it with the game folder to keep the accounts when the server moves.

## 4. Administer it

In the terminal of the server (or the command line of the panel), `help` lists the commands:

| Command | Effect |
| --- | --- |
| `stats` | Network stats of the server: packets and bytes, sent and received. |
| `stats <username>` | The same for one connected player. |
| `rooms` | The open rooms: players, level, rules. |
| `players` | The players: room, seat, IP and port. |
| `scores` | The 10 best scores. |
| `kick <username>` | Removes a player from its room. |
| `ban <username>`, `unban <username>` | Refuses an account for good (kicked at once), or accepts it again. |
| `say <message>` | Sends a message to every player, as `[SERVER]`. |
| `quit` | Shuts the server down (Ctrl+C too). |

An account flagged `"admin": true` in the database (edited by hand, the server stopped) can also type cheats in
the chat of a game (`/cheat`, see [game designer](game_designer.md)), checked by the server.

### The admin panel

`./r-type_server` without `--cli` starts `utils/server_gui.py` (Tkinter), which runs the server itself with `--cli`
and shows its log in color, filtered by category (`[server]`, `[room N]`, `[chat]`, `[admin]`, `[accounts]`,
`[cheat]`, `[rate]`, errors), a command line, and the tables of the rooms, players and scores, refreshed by itself.

### The log

Every line is tagged with what it is about: `[server]` (start, files read), `[room 3]` (a room: opened with its
level and rules, players joining and leaving, waves, boss, level done), `[accounts]` (registrations, logins
refused), `[rate]` (a client over the packet limit), `[chat]`, `[cheat]`, `[admin]`. The scripts write in it with
`game.log()`, tagged with their room.

## 5. Run it on a VPS

The server needs no display and no GPU: take the Linux archive of a [release](https://github.com/hexoneer/r-type/releases)
(or build with `-DRTYPE_BUILD_CLIENT=OFF`), then:

```sh
sudo apt install libpython3.12            # the Python runtime the scripts need
./r-type_server --cli -p 4242             # under tmux, screen or a systemd service
```

- Open UDP port 4242 in the firewall of the VPS.
- Keep the account database (`accounts.json` next to the server in a release) between restarts and save it.
- The clients must have the same data files as the server (`entities.json`, `rules.json`, the levels): the
  protocol only carries numbers that point into them.
- Nothing is encrypted (see the [technical study](technical-study.md), security): a public server should not
  share its players' passwords with anything else.
