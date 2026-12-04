# R-Type networking: how it works

> A guide to the networking layer: where the files are, what each function does, and how a packet travels from the client to the server.
>
> The protocol itself is specified in the [RFC](RFC_RTYPE_PROTOCOL.txt): it is the reference for every value (opcodes, sizes, delays, refusal reasons).

---

## 1. Where the files are

The generic part is in the **engine** (it knows nothing about R-Type), the R-Type protocol in the game:

```
engine/modules/network/             ← namespace net: any game can use it
├── BinaryWriter.hpp/.cpp           ← turns numbers into bytes
├── BinaryReader.hpp/.cpp           ← turns bytes into numbers
├── NetError.hpp                    ← ProtocolError, thrown when a packet is invalid
├── PacketFormat.hpp/.cpp           ← builds / checks the 10-byte header (magic, version and types given by the game)
├── Reliability.hpp/.cpp            ← sequences (SequenceFilter), resends (ReliableSender), duplicates (ReliableReceiver)
├── UdpSocket.hpp/.cpp              ← the "phone": sends and receives bytes (shared library libshared_network)
└── ThreadSafeQueue.hpp             ← the mailbox between two threads

games/rtype/
├── shared/protocol/                ← used by BOTH the client and the server
│   ├── ProtocolError.hpp           ← rtype::protocol names for the engine classes (BinaryReader, BinaryWriter, ProtocolError)
│   ├── OpCode.hpp                  ← the list of message types
│   ├── Packet.hpp/.cpp             ← the R-Type PacketFormat (magic "RT", version, opcodes)
│   └── Messages.hpp/.cpp           ← every message struct
├── server/src/network/
│   └── NetServer.hpp/.cpp          ← server-side networking (rooms of 4 players)
└── client/src/network/
    └── NetClient.hpp/.cpp          ← client-side networking (1 server)
```

The layers, from the lowest to the highest:

```
Game (logic / rendering)
        ↕  poll() / send() / broadcast()
NetServer / NetClient       ← handles the players, the timeouts, the threads
        ↕
Packet + Messages           ← R-Type opcodes and structs (game)
        ↕
PacketFormat + Reliability  ← header, sequences, resends (engine)
        ↕
BinaryWriter / BinaryReader ← numbers ↔ bytes (engine)
        ↕
UdpSocket                   ← bytes ↔ network
```

---

## 2. Basic ideas

### A byte
A byte = 8 bits = a value from 0 to 255 (`uint8_t`). A `uint16_t` = 2 bytes, a `uint32_t` = 4 bytes.

### Little endian
On the network, the **least significant byte is always sent first**. This is **our choice** in the protocol: no big ↔ little endian conversion is needed.

`0x1234` goes over the network as `34 12`.

A struct is never sent with `memcpy`: values are split with `>>` and `& 0xFF`, then put back together with `<<` and `|`. Since this is plain arithmetic, it works on any machine.

### A packet = envelope + letter

```
| header (10 bytes) | payload (0 to 1190 bytes) |
```

**The header** (the envelope):

| Field | Size | Role |
|---|---|---|
| magic | u16 | `0x5254` ("RT") → "this is an R-Type packet" |
| version | u8 | `15` → protocol version (15 since the world sync, 13 since the color blind mode and the keys in the settings, 12 since the boss life, 11 since the pause, 10 since the entity kinds, 9 since the levels, 8 since the settings, 7 since the scoreboard, 6 since the chat, 5 since the accounts, 4 since `EntityUpdate` carries the server tick, 3 since the room list messages, 2 since `Connect` carries a room id: older clients are dropped by `parsePacket`). The history is in section 14 of the [RFC](RFC_RTYPE_PROTOCOL.txt) |
| opcode | u8 | the message type (Connect, PlayerInput...) |
| sequence | u32 | packet number, +1 on every send of the session (see the reliability section below) |
| payloadSize | u16 | size of the letter |

**The payload** (the letter): the content of the message. It can be empty (Heartbeat, Disconnect → the opcode is enough, the sender is already known from its IP/port).

Maximum packet size: **1200 bytes** (so that it is not fragmented by the network).

### Never trust what you receive
Anything coming from the network may be wrong, truncated or tampered with. So **everything** is checked before being used: the size, the magic, the version, the opcode, the enums (`< Count`), the floats (no NaN / infinity), the key bits (`keys & ~ALL_KEYS_MASK`).

---

## 3. The protocol: serialization in `engine/modules/network/`, messages in `shared/protocol/`

### BinaryWriter: numbers → bytes
Writes into a growing `std::vector<uint8_t>`.

| Function | What it does |
|---|---|
| `writeU8(v)` | appends 1 byte |
| `writeU16(v)` | appends 2 bytes with a loop: `(v >> (i*8)) & 0xFF` |
| `writeU32(v)` | same, 4 bytes |
| `writeFloat(f)` | copies the 32 bits of the float into a `uint32_t` (`memcpy`), then `writeU32` |
| `writeBytes(data, n)` | appends n bytes as is |
| `writeString(str)` | `u8` length, then the raw bytes (255 max) |
| `getData()` | returns the byte vector |
| `getSize()` | its size |

Example: `writeU16(0x1234)` → iteration 0: `0x1234 >> 0 & 0xFF = 0x34`, iteration 1: `0x1234 >> 8 & 0xFF = 0x12` → `[34, 12]`.

### BinaryReader: bytes → numbers
Reads a byte array with a moving position `_pos`.

| Function | What it does |
|---|---|
| `need(n)` | checks that n bytes are left (`n > remaining()` → `ProtocolError`). Never `_pos + n > size` (overflow) |
| `readU8/U16/U32()` | reads and reassembles the bytes: `result |= byte << (i*8)` |
| `readFloat()` | `readU32` then `memcpy` into a float, and rejects NaN / infinity |
| `readBytes(n)` | reads n raw bytes |
| `readString()` | `readU8` length, then that many raw bytes |
| `remaining()` | how many bytes are left to read |
| `expectEnd()` | throws an error if extra bytes are left |

### ProtocolError
The exception thrown by the Reader or by the `deserialize` functions when a packet is invalid. It is **always caught** (in `parsePacket`, `decode`, `sendRaw`) → the packet is dropped, the program never crashes.

### OpCode: the list of messages

| OpCode | Value | Meaning | Payload |
|---|---|---|---|
| Connect | 0x01 | client → server: "I want to play" | `u32 roomId` (`ANY_ROOM = 0xFFFFFFFF`: the server picks), `u8 level` (of the room if this Connect opens it), `u64 token` (from a previous Login), `u8 count` + count × `u16` (the rules of the room if this Connect opens it, one per rule of `rules.json`; 0: the defaults) |
| ConnectAck | 0x02 | server → client: "OK, you are player n of room r" | `u32 roomId, u8 playerId, u8 level` (the level of the room) |
| Disconnect | 0x03 | client → server: "I am leaving" | empty |
| Heartbeat | 0x04 | "I am still here" | empty |
| Ack | 0x05 | client → server: "I received this reliable packet" | `u32 sequence` |
| ConnectRefused | 0x06 | server → client: "you cannot join" | `u8 reason` (`RoomFull = 0`, `InvalidRoom = 1`, `ServerFull = 2`, `NotAuthenticated = 3`, `InvalidLevel = 4`) |
| RoomListRequest | 0x07 | client → server: "which rooms are open?" (no need to be connected) | empty |
| RoomList | 0x08 | server → client: the open rooms | `u8 count` + count × `(u32 roomId, u8 playerCount, u8 level, u8 preset)` (`preset`: the difficulty of its rules, `0xFF` for custom rules) |
| Register | 0x09 | client → server: "create my account" | `str username, str password` |
| Login | 0x0A | client → server: "log me in" | `str username, str password` |
| AuthResult | 0x0B | server → client: the outcome, with a session token on success | `u8 result` (`Ok = 0`, `WrongPassword = 1`, `UnknownUser = 2`, `NameTaken = 3`, `InvalidName = 4`, `AlreadyLoggedIn = 5`, `InvalidPassword = 6`, `Banned = 7`), `u64 token` |
| PlayerInput | 0x10 | client → server: the keys | `u32 tick, u8 keys` |
| EntitySpawn | 0x20 | "an entity appears" | `u32 id, u8 type, f32 x, f32 y` |
| EntityUpdate | 0x21 | "here are the positions", every `SNAPSHOT_INTERVAL_TICKS` ticks (30 Hz) | `u32 serverTick, u16 count` + count × `(u32 id, f32 x, f32 y)` |
| EntityDestroy | 0x22 | "this entity disappears" | `u32 id` |
| WorldSync | 0x23 | "here is every living entity", every `WORLD_SYNC_INTERVAL_TICKS` ticks (5 s), not acknowledged: the client fixes a spawn or a destroy it missed | `u32 serverTick, u8 chunkIndex, u8 chunkCount, u16 count` + count × `(u32 id, u8 kind, f32 x, f32 y)` |
| PlayerLeft | 0x31 | "this player left" | `u8 playerId, u8 reason` |
| Kicked | 0x32 | server → removed client only: "the admin removed you" (sent 3 times, not acknowledged) | `u8 reason` (`Kicked = 0`, `Banned = 1`, `Finished = 2`: the last level is beaten) |
| GameStatus | 0x33 | "names, lives and scores": sent when they change and every second, an older one is ignored | `u8 gameOver, u8 count` + count × `(u8 playerId, u8 lives, u32 score, u8 paused, str username)` + `u8 boss` (life in %, 0: no boss) |
| LevelChange | 0x34 | server → room, reliable: "the boss is beaten, we go on with this level" | `u8 level` |
| ChatSend | 0x40 | client → server: a line of chat for the room (seated, one every 500 ms at most) | `str text` (1 to 128 printable ASCII characters) |
| ChatMessage | 0x41 | server → room, reliable: a line of chat | `str username` (empty: a message of the server admin), `str text` |
| CheatSend | 0x42 | client → server: a cheat, run only if the account is admin (checked by the server) | `str text` (`"<name> [arguments]"`) |
| ScoreboardRequest | 0x50 | client → server: "what are the best scores?" (no need to be seated) | empty |
| ScoreboardMsg | 0x51 | server → client: the 10 best scores of the accounts, highest first | `u8 count` (≤ 10) + count × `(str username, u32 score)` |
| SettingsRequest | 0x60 | client → server: "what settings did I save?" (token, no need to be seated) | `u64 token` |
| SettingsSave | 0x61 | client → server: "store these settings in my account" (token, no need to be seated) | `u64 token` + settings |
| SettingsMsg | 0x62 | server → client: the stored settings, answer to both | `u8 hasSettings` (0 or 1) + settings if 1 |
| VoiceSend | 0x70 | client → server: 20 ms of the voice of the player (push-to-talk) | `u16 size` + one Opus frame (1 to 600 bytes) |
| VoiceFrame | 0x71 | server → the other players of the room: a voice frame | `u8 playerId, u16 size` + the Opus frame |

`isValidOpCode(byte)`: checks that a received byte is a known opcode **before** doing the `static_cast`.

`isReliable(opcode)`: `EntitySpawn`, `EntityDestroy`, `PlayerLeft`, `LevelChange` and `ChatMessage` must be acknowledged. `hasNoPayload(opcode)`: `Disconnect`, `Heartbeat`, `RoomListRequest` and `ScoreboardRequest` must have an empty payload.

### Authentication
A `str` is a `u8` length followed by the raw bytes (255 bytes max).

Before joining, a client registers an account (`Register`) or logs in
(`Login`); on success the server answers `AuthResult` with a **session
token**, which the client then carries in its `Connect` message. A
`Connect` without a valid token is refused with `NotAuthenticated`.
Passwords are hashed server-side (SHA-256); the wire format itself is not
encrypted.

To add a message: a new opcode in the enum + a struct in `Messages` + `serialize`/`deserialize`.

### Packet: the envelope

| Function | What it does |
|---|---|
| `buildPacket(opcode, sequence, payload)` | writes the 10-byte header + appends the payload. Throws `ProtocolError` if the payload is too big |
| `parsePacket(data, size)` | reads the header, checks magic / version / opcode / `payloadSize == what is left` / no payload on the opcodes that have none. Returns a `std::optional<Packet>`: `nullopt` if the packet is invalid. `noexcept` (it catches everything) |

Both call the engine: `packetFormat()` is a `net::PacketFormat` filled with the R-Type magic, version, `isValidOpCode` and `hasNoPayload`, and `PacketFormat::build()` / `parse()` do the work. Another game gives its own values.

### Messages: the letters
Each message is a struct with:
- `static constexpr OpCode opcode` → its type;
- `serialize(BinaryWriter&)` → writes its fields in order;
- `static deserialize(BinaryReader&)` → reads the fields **in the same order** and checks the values.

Key points:
- **PlayerInputMsg**: `keys` is a bit mask (Up=1, Down=2, Left=4, Right=8, Shoot=16, Pause=32: set while the pause screen is open, the whole room stops). Up + Shoot = `0x11`. If `keys & ~ALL_KEYS_MASK` ≠ 0 → rejected.
- **EntitySpawnMsg**: the kind is a raw `uint8_t`, the position of the entity in `games/rtype/entities.json` (shared by the server and the clients); any value is accepted, the client does not show a kind it does not know.
- **EntityUpdateMsg**: `count <= 98` **and** `count × 12 <= remaining()` are checked **before** looping. At most 98 entities per packet (otherwise > 1200 bytes) → the server must split the update.
- **WorldSyncMsg**: `chunkCount >= 1`, `chunkIndex < chunkCount`, `count <= 90` **and** `count × 13 <= remaining()` are checked **before** looping. The server splits the world over `chunkCount` packets.

### Periodic resync (WorldSync)

EntitySpawn and EntityDestroy are reliable, but a client can still end up with a ghost or a missing entity. Every 5 seconds the server's `NetSendSystem::sendWorldSync` broadcasts `gamelogic::snapshot()` split in chunks. On the client, `WorldSyncTracker` ([WorldSyncTracker.hpp](../games/rtype/client/src/network/WorldSyncTracker.hpp)) puts the chunks back together (a sync with a lost chunk, or older than the last complete one, is dropped) and compares the sync with `_world`. A difference is only fixed once **2 syncs in a row** agree on it, so an EntitySpawn or EntityDestroy that overtakes a sync (UDP reorders) is never undone. `ClientNetSystem::applyWorldSync` then creates the missing entities with `spawnEntity` (no shot sound) and removes the ghosts without an explosion.
- **PlayerLeftMsg**: contains the reason (`Quit` or `Timeout`).
- **RoomListMsg**: `count <= MAX_ROOMS` (32) **and** `count × 6 <= remaining()` are checked before looping; each `roomId < MAX_ROOMS`, `playerCount <= MAX_PLAYERS` and `level < MAX_LEVELS`.
- **ConnectMsg / ConnectAckMsg**: `level < MAX_LEVELS` (16).
- **ScoreboardMsg**: `count <= MAX_SCOREBOARD_ENTRIES` (10); each username is 3 to 16 valid characters (`isValidUsernameChar`). At most 1 + 10 × (1 + 16 + 4) = 211 bytes.

### Scoreboard
The score is **computed by the server** (the room's `gamelogic`), never sent by a client: a cheater cannot claim "I scored 999999".
When the game of a player ends (last life lost, player leaves or is disconnected, new game), `gamelogic` queues `(username, score)`;
the room's `NetSendSystem` hands them to `NetServer::submitScore`, which `asio::post`s to the network thread (the only one that touches
`AccountStore`). `AccountStore::submitScore` keeps the score only if it beats the account's `best_score`, and only then writes
`accounts.json`; a record is announced in the chat of the player's room (`"alice: new record 4200!"`). Sending the same score twice is harmless.
`ScoreboardRequest` is answered before `findPlayer`, like `RoomListRequest`, so the menu can show it right after the login.
Client side: `NetClient::requestScoreboard()`, then `pollScoreboard()`. Admin console: `scores`.

### Settings
The server is only a **safe**: it stores the settings in the account (`accounts.json`) and gives them back, it never uses them.
The settings block is 19 bytes: `u8 masterVolume, u8 musicVolume, u8 effectsVolume` (0 to 100), `u16 width` (640 to 7680),
`u16 height` (360 to 4320), `u8 fullscreen` (0 or 1), `u8 colorblind` (0 off to 3 tritanopia), `u16 keys[5]` (the keys of
move up, down, left, right and shoot, codes of the client's `Keyboard` enum, 0: default); `isValidSettings()` checks it on both sides.
The messages arrive in the menu, before the client is seated: `handleSettings` runs before `findPlayer`, finds the account with the
**token** of the login, and drops the message unless the token is bound to the sender's endpoint (a stolen token is not enough).
`AccountStore::setSettings` only writes `accounts.json` when the values change, so a flood of identical `SettingsSave` costs nothing.
Client side: `NetClient::requestSettings()` right after the login, `saveSettings()` when the player changes them, answers in
`pollSettings()`. Not acknowledged: resent every 500 ms, 5 times at most. `hasSettings == 0` (first login) → the client saves its defaults.
**The client must limit the window to the size of its screen** (`GetMonitorWidth`/`GetMonitorHeight`): settings saved on a big screen may not fit.
The client also keeps a local copy in `client_settings.json` (next to `games/rtype/assets/`, not versioned), with the last username that logged in:
it is the only copy before a login (OPTIONS from the main screen), and follows the account after it. At launch, the window opens with
these settings and the login screen is prefilled with the username.

---

## 4. `engine/modules/network/`: the transport

### UdpSocket: the phone
It knows nothing about the protocol: it sends and receives **raw bytes**.

| Function | What it does |
|---|---|
| `UdpSocket(ctx, port)` | opens the socket on this port (port `0` = the OS picks one, for the client) |
| `startReceive(handler)` | stores the handler (the function to call when a packet arrives) and starts `doReceive` |
| `doReceive()` (private) | `async_receive_from`: "tell me when a packet arrives". In the lambda: calls the handler, then **restarts itself** (otherwise only one packet would be received). On `operation_aborted` or a closed socket → it stops |
| `sendTo(data, endpoint)` | sends the bytes (synchronous, with an `error_code` → no exception) |
| `getLocalPort()` | the port actually in use |
| `close()` | closes the socket |
| `cancel()` | aborts the pending receive (its handler gets `operation_aborted` and does not restart) |

The handler is a lambda `[this](data, size, from) { onReceive(data, size, from); }`: `[this]` makes it possible to call a member function from the lambda.

### ThreadSafeQueue<T>: the mailbox
The **only** thing shared between the network thread and the game thread. Every function takes a `std::lock_guard` (the mutex is released automatically, even if an exception is thrown).

| Function | What it does |
|---|---|
| `push(item)` | drops a letter (network thread) |
| `tryPop()` | takes a letter if there is one, `nullopt` otherwise (game thread). Never blocks |
| `empty()` / `size()` | look into the mailbox |

It is a template → all the code is in the `.hpp` (the compiler must see the code for each `T`).

---

## 5. Threads: THE rule

There are **two threads**:
- **Network thread**: it runs `_ctx.run()`. This is the Asio loop: it waits for an event (packet received, timer, `post`) and calls the matching handler.
- **Game thread**: the game loop (60 times per second).

**Rule**: the socket, the sessions, `_sequence`, `_lastSent`... are **only** touched by the network thread.

| Direction | How |
|---|---|
| network → game | `ThreadSafeQueue` + `poll()` (the mailbox) |
| game → network | `asio::post(_ctx, lambda)` (hands a job over to the network thread) |
| read the state | `std::atomic` (`_state`, `_playerId`) |

### Asio in 4 words
- `io_context` (`_ctx`): the event loop.
- `_ctx.run()`: runs the loop (blocks as long as there is work → for us, forever).
- `_ctx.stop()`: "stop" (returns immediately; the running handler finishes first).
- `_ctx.restart()`: clears the "stopped" flag before a new `run()`.

### `std::thread`
- `std::thread(lambda)`: the thread **starts immediately**.
- `joinable()`: "there is a thread to wait for" (even if it already finished, as long as `join` was not called).
- `join()`: **waits** for the thread to finish.
- Always `stop()` **then** `join()`. Without `stop`, `join` waits forever. Without `join`, destroying the thread → `std::terminate` (crash).

It is like closing a restaurant: `stop()` = shouting "we're closing!", `join()` = waiting at the door until the waiter has served the last dish and left.

---

## 6. `server/network/NetServer`: server networking

Every client talks to the **same port**; the server splits them into **rooms** of up to **4 players** (`MAX_PLAYERS`), each room being a separate game.

- `_rooms` is a `std::map<roomId, Room>`, a `Room` being a generation (a number for each opening of the room) and a `std::array<std::optional<ClientSession>, 4>` (empty = free slot). A `ClientSession` holds the `endpoint`, `lastSeen`, its send and reception sequences and its `pending` reliable packets.
- A client is located by a `Seat { roomId, playerId }`: `playerId` is the slot **inside its room** (0 to 3), this is what `ConnectAck` sends back, with the `roomId`.
- Matchmaking: the `Connect` carries a `roomId`, picked by the player in the room menu of the client ("Quick join" = `ANY_ROOM`, "New room" = the smallest id that is not open, or one of the listed rooms).
  - Room ids go from `0` to `MAX_ROOMS - 1` (31).
  - `ANY_ROOM`: the client takes the first free slot of an open room. When every room is full, a new room is opened with the **smallest free id**. 32 rooms open and full → `ConnectRefused(ServerFull)`.
  - A room id: the client joins that room if it is open and has a free slot, opens it if it is not open (again if it was closed). A full room → `ConnectRefused(RoomFull)`, an id `>= MAX_ROOMS` → `ConnectRefused(InvalidRoom)`.
  - A refused client goes back to the room menu right away and shows the reason, instead of retrying 10 times.
- Room list: anyone, seated or not, can send a `RoomListRequest`; the server answers a `RoomList` with every open room, its number of players and its level (`sendRoomList`).
- Levels: the `RoomsSystem` reads the level list (`games/rtype/scenes/levels.json`) at start and gives its size to `NetServer::setLevelCount`. A `Connect` with a level out of the list is refused (`InvalidLevel`). A room opened by a `Connect` plays its level (`_roomLevels`, erased with the room); a quick join enters any open room whatever its level. The level travels in the `Connected` event, and the `RoomsSystem` builds the `Room` with that scene.
- When the last player of a room leaves, the room is erased and a `RoomClosed` event is pushed. The id can then be opened again.

On the game side, `RoomsSystem` (`server/src/GameLogic/`) polls the events, creates a `Room` (its own `gamelogic`, `Engine` and systems) on the first event of a room id it does not have, pushes each event into the inbox of its room, and destroys the room as soon as `RoomClosed` is polled. The events are in order: those before `RoomClosed` belong to the old room, those after it to a new room with the same id.

**Each room runs on its own thread**: its constructor starts a thread that loops on `_engine.step()` (+ 1 ms sleep), its destructor sets `_running = false` and `join()`s it. The main thread only dispatches the events. The inbox of a room is a `ThreadSafeQueue`, because the main thread pushes into it while the room's thread pops from it. `sendTo` / `broadcast` can be called from every room's thread: they only `asio::post` to the network thread.

### What the game uses (public)

| Function | Thread | What it does |
|---|---|---|
| `NetServer(port)` | game | creates the socket and the timers (initializer list: `_socket(_ctx, port), _timeoutTimer(_ctx), _resendTimer(_ctx)`) |
| `~NetServer()` | game | calls `stop()` |
| `start()` | game | already started → nothing. Otherwise `restart`, `startReceive`, `scheduleTimeoutCheck`, `scheduleResend`, starts the thread running `_ctx.run()` |
| `stop()` | game | not started → nothing. Otherwise `_ctx.stop()` + `_thread.join()` |
| `poll()` | game | `_events.tryPop()` → the next `NetEvent` (of any room) |
| `sendTo<Msg>(roomId, generation, playerId, msg)` | game | serializes the message then `postSend(roomId, generation, playerId, ...)` |
| `broadcast<Msg>(roomId, generation, msg)` | game | serializes then `postSend(roomId, generation, std::nullopt, ...)` → to everyone in the room |

### NetEvent: what goes into the mailbox

Every event carries the `roomId`, the `generation` of the room and the `playerId` (slot in the room) it is about.

| Type | Pushed by | Meaning for the game |
|---|---|---|
| `Connected` | `handleConnect` | new player → create their ship |
| `Disconnected` (+ `reason`) | `handleDisconnect` | player left → remove their ship |
| `Message` (+ `opcode`, `payload`) | `onReceive` | the player sent something (e.g. PlayerInput) |
| `RoomClosed` | `handleDisconnect` | the last player of the room left → destroy the room |

`event.decode<PlayerInputMsg>()` → checks the opcode, reads the payload with a `BinaryReader`, `deserialize`, `expectEnd`. Returns `nullopt` if the message is invalid.

`Heartbeat` and `Ack` messages and raw `Connect`/`Disconnect` messages **never** go into the mailbox: the NetServer handles them itself.

### Internals (private, network thread only)

| Function | What it does |
|---|---|
| `onReceive(data, size, from)` | `parsePacket` → invalid packets are dropped. `Connect` → decodes `ConnectMsg` (malformed = dropped) → `handleConnect(from, roomId)` (first, because the sender is not a player yet). `RoomListRequest` → `sendRoomList(from)` (same reason). Otherwise `findPlayer(from)` → unknown sender = dropped. Updates `lastSeen`. `acceptSequence` → duplicate or late state = dropped. Then `switch`: Heartbeat → answers a Heartbeat; Disconnect → `handleDisconnect(Quit)`; Ack → removes the packet from `pending`; anything else → `NetEvent Message` into the queue (payload `std::move`d) |
| `handleConnect(from, roomId)` | already connected? → the client starts over (their first ack may have been lost): clears `pending`, sends the `ConnectAck` again, resets the reception sequencing, pushes `Disconnected` then `Connected`. Otherwise `findFreeSeat(roomId)` → a reason → `sendPacket(from, ConnectRefused)`. Otherwise creates the session, sends `ConnectAck`, pushes `Connected` |
| `sendRoomList(to)` | builds a `RoomListMsg` from `_rooms` (id + number of used slots) and `sendPacket`s it straight to the endpoint |
| `handleDisconnect(seat, reason)` | checks that the seat is used. Frees the slot, pushes `Disconnected`. Room now empty → erases it and pushes `RoomClosed`; otherwise `broadcastRaw(PlayerLeft)` to the others of the room |
| `sendPacket(endpoint, sequence, opcode, payload)` | `buildPacket(opcode, sequence, payload)`, `sendTo(endpoint)`, returns the bytes. Also used for clients that are not seated (`ConnectRefused` and `RoomList`, sequence 0) |
| `sendRaw(seat, opcode, payload)` | checks the seat and the session, takes the next `sendSequence` of the client, `sendPacket` to its endpoint, keeps the bytes in `pending` if the opcode is reliable. Catches `ProtocolError` |
| `broadcastRaw(roomId, opcode, payload)` | loops over the 4 slots of the room → `sendRaw` for each connected player |
| `postSend(roomId, generation, id?, opcode, payload)` | `asio::post`: hands the send over to the network thread, which drops it if the room was closed since (other generation). Lambda `[this, roomId, generation, playerId, opcode, payload = std::move(payload)]` → the values are **copied / moved** into the lambda, because it will run later, when the function's variables no longer exist |
| `findPlayer(endpoint)` | which seat (room + slot) has this IP/port? |
| `findFreeSeat(roomId)` | `std::variant<Seat, RefuseReason>`: the seat (a free slot of an open room, or slot 0 of a new room), or why there is none |
| `session(seat)` | pointer to the slot of a seat, `nullptr` if the room does not exist |
| `checkTimeouts()` | collects every player with `now - lastSeen > 3 s`, then `handleDisconnect(Timeout)` for each (collected first: a disconnection can erase a room) |
| `scheduleTimeoutCheck()` | 500 ms timer → `checkTimeouts` → restarts itself. `operation_aborted` → stops |
| `acceptSequence(client, sequence, opcode)` | the `net::SequenceFilter` of the session: the first packet sets the reception sequence. Same sequence → duplicate, dropped. Newer → accepted. Older → dropped if it is a state message (`PlayerInput`, `Heartbeat`, `VoiceSend`), accepted otherwise |
| `scheduleResend()` | 100 ms timer → `resendPending` → restarts itself |
| `resendPending()` | `net::ReliableSender::resendDue()` of each session: sends again the same bytes of every packet of `pending` last sent 200 ms ago or more. Already resent 10 times → `handleDisconnect(Timeout)` |

Constants: `MAX_ROOMS = 32`, `TIMEOUT = 3 s`, `TIMEOUT_CHECK_INTERVAL = 500 ms`, `RESEND_INTERVAL = 100 ms`, `RESEND_DELAY = 200 ms`, `MAX_RETRIES = 10`.

---

## 7. `client/src/network/NetClient`: client networking

Like the server, but simpler: **a single** peer (`_server`), no sessions.

### States (`std::atomic<State>`)
```
Disconnected ──connect()──► Connecting ──ConnectAck received──► Connected
      ▲                         │ 10 attempts / ConnectRefused       │ disconnect() / server silent for 3 s
      └─────────────────────────┴────────────────────────────────────┘
```

`_playerId` (`std::atomic<int>`) is **-1** = "no id yet" (sentinel value: real ids go from 0 to 3). It is an `int` and not a `uint8_t`, because a `uint8_t` cannot hold -1.

### What the game uses (public)

| Function | What it does |
|---|---|
| `NetClient()` | `_socket(_ctx, 0)` (port picked by the OS), `_timer(_ctx)` |
| `~NetClient()` | `disconnect()` |
| `connect(host, port, roomId = ANY_ROOM)` | already started → nothing. Resolves the address (resolver) → `_server = results.begin()->endpoint()` (error or no result → `Disconnected`). Sets `Connecting`, `_playerId = -1`, resets the counters. `restart`, `startReceive`, sends a first `Connect(roomId)` (fine here: the thread is not started yet), `scheduleTick`, starts the thread |
| `browse(host, port)` | already started → nothing. Resolves the address (fails → `false`). Stays `Disconnected` with `_browsing = true`, empties `_roomLists`, sends a first `RoomListRequest`, starts the thread. The tick then asks again every second, until `disconnect()` |
| `pollRoomList()` | `_roomLists.tryPop()` → the next `RoomListMsg` received while browsing |
| `disconnect()` | thread not joinable → nothing. `_ctx.stop()` + `join()` **first**, then `_socket.cancel()` (otherwise the pending receive stays next to the one of the next `connect()`/`browse()`: both write into the same buffer and packets are lost), **then** sends `Disconnect` if it was `Connected` (nobody else touches the socket anymore, and `send_to` is synchronous). Then `Disconnected`, `_browsing = false`, `_playerId = -1` |
| `getState()` | returns `_state` |
| `getPlayerId()` | reads `_playerId` **only once** → `-1` = `nullopt`, otherwise the id |
| `getRefuseReason()` | same with `_refuseReason`: why the last `connect()` was refused, `nullopt` if it was not |
| `poll()` | `_messages.tryPop()` → the next `ServerMessage { opcode, payload }` |
| `send<Msg>(msg)` | serializes → `postSend` |

### Internals (network thread)

| Function | What it does |
|---|---|
| `sendRaw(opcode, payload)` | `buildPacket`, `_sequence++`, `sendTo(_server)`, `_lastSent = now`. Catches `ProtocolError` |
| `postSend(opcode, payload)` | `asio::post` → `sendRaw` (like the server, without playerId) |
| `onReceive(data, size, from)` | `from != _server` → dropped. `parsePacket`. `_lastReceived = now`. Anything but `ConnectAck`, `ConnectRefused` and `RoomList` is dropped when not `Connected`; a reliable message is acknowledged (`sendAck`) then dropped if it was already handled (`_handledReliable`, a `net::ReliableReceiver`); `acceptSequence` (a `net::SequenceFilter`) drops duplicates and late state messages (`EntityUpdate`, `Heartbeat`, `GameStatus`, `VoiceFrame`). `ConnectAck` (only while `Connecting`) → `_playerId`, `Connected`. `RoomList` (only while browsing) → into `_roomLists`. `ConnectRefused` → `_refuseReason` (set before the state), `Disconnected`. Heartbeat → nothing. Anything else → `ServerMessage` into the queue |
| `scheduleTick()` / `tick()` | timer that restarts itself. `Connecting`: sends `Connect` again every 500 ms, gives up after 10 attempts → `Disconnected`. `Connected`: nothing received for 3 s → `Disconnected`; forgets the handled reliable sequences older than 1000; nothing sent for 500 ms → `Heartbeat`. `Disconnected` and browsing: `RoomListRequest` every second |

Constants: `CONNECT_RETRY_INTERVAL = 500 ms`, `MAX_CONNECT_ATTEMPTS = 10`, `HEARTBEAT_INTERVAL = 500 ms`, `SERVER_TIMEOUT = 3 s`, `ROOM_LIST_INTERVAL = 1 s`.

---

## 8. The full journey of a packet

### The client presses ↑ + Shoot

```
CLIENT                                          SERVER
──────                                          ──────
[game] keys = Up | Shoot (0x11)
[game] client.send(PlayerInputMsg{tick, 0x11})
        serialize → [tick 4 bytes][11]
        postSend → asio::post
[network] sendRaw → buildPacket (+header) → sendTo
                     ─────── UDP ───────►
                                                [network] UdpSocket → onReceive
                                                  parsePacket (checks the header)
                                                  findPlayer → player 0, lastSeen
                                                  NetEvent{Message, 0, PlayerInput, payload}
                                                  → _events.push
                                                [game] tick: poll()
                                                  decode<PlayerInputMsg>() (BinaryReader)
                                                  ship 0 moves up + missile created
                                                  broadcast(EntityUpdate / EntitySpawn)
                     ◄────── UDP ────────
[network] onReceive → parsePacket
  → ServerMessage → _messages.push
[game] poll() → decode<EntityUpdateMsg>()
  → moves the sprites
```

### Why the client sends its keys and not its position
**Authoritative server**: the client only says what it **wants** to do, the server decides what **happens** (speed, collisions, deaths). This prevents cheating ("I teleport myself"), and everyone sees the same game. The server is the referee.

On the server game logic side:
- the **last keys** of each player are kept (if a packet is lost, the last ones are reused);
- shooting has a **cooldown**.

---
