# Technical and comparative study

Why each technology of the project was chosen, what alternatives were
considered, and what the choice implies. The subject imposes some
requirements outright: section 1 states them and where the project
complies. Section 2 covers the decisions made *within* those
constraints, and section 3 the genuinely free choices — each with a
comparison grid (criteria × candidates, the project's pick in **bold**)
and the team's justification. Section 4 compares the algorithms and
data structures at the heart of the engine and the network, section 5
the security of the server; the storage is section 3.7.

## 1. Constraints and compliance (imposed, not chosen)

| Requirement | Where the project complies |
|---|---|
| C++ (the unit is Advanced C++) | the whole codebase, C++20 |
| Networked game, authoritative server | clients send inputs only; the server owns the world, spawns, collisions, scores |
| Multithreaded server (never blocks on clients) | a network thread (Asio), one simulation thread per room, a `ThreadSafeQueue` between them |
| Server must survive a client crash and notify the room | session timeouts, `PlayerLeft` with the reason |
| Binary protocol | little-endian `BinaryWriter`/`BinaryReader`, fixed 10-byte header |
| UDP for all in-game communications | pure UDP, game and voice (no TCP channel: justification below) |
| Malformed packets must never crash either side | magic / version / opcode / sequence / payload-size validation, `ProtocolError` always caught, payload always fully read or rejected |
| Server notifies spawns, moves, destructions, kills | `EntitySpawn`, `EntityUpdate`, `EntityDestroy`, `PlayerLeft` |
| Game not tied to CPU speed — timers | the fixed-timestep engine clock (see 2.3) |
| Arrow keys move the players | arrows always active, on top of the remappable bindings |
| Four players distinctly identifiable | per-player name drawn above the ship, colors, HUD blocks |
| Engine with decoupled rendering / networking / game logic | one module = one library (`engine/core`, `network`, `physics`, `render`, `audio`, `input`), linked per target |
| Documented protocol (a client could be written from the docs) | the RFC + [Network.md](Network.md) |
| Documentation in English, modern interlinked site, accessibility | this Sphinx site, [accessibility.md](accessibility.md) |
| (Part 2 track) reliable delivery despite UDP | Ack + sequence + duplicate filtering (see 2.2) |

## 2. Decisions within the constraints

### 2.1 Serialization: hand-written binary encoding (vs binary IPC formats)

| Criterion | **Hand-written (`BinaryWriter`/`BinaryReader`)** | MessagePack | FlatBuffers | protobuf |
|---|---|---|---|---|
| Bytes on the wire | **exactly the fields, nothing else** | per-field type tags | offset tables | varints + field tags |
| Control over the byte layout | **total** (10-byte header, chosen u8/u16/u32) | none (format-defined) | partial | none (schema-defined) |
| Precision of the validation | **exact**: `need()` per read, `expectEnd()` rejects trailing bytes | structural only | structural only | structural only |
| Build complexity | **none** (no codegen, no schema) | low | schema + `flatc` codegen | `.proto` + `protoc` codegen |
| Learning value | **the whole pipeline, including its pitfalls** | black box | black box | black box |
| Fit for a ~15-message protocol | **proportionate** | overkill | overkill | overkill |

**Motivation.** The subject imposed a binary protocol; once it did, the
team chose to build the encoding rather than delegate it — for three
reasons. First, the pedagogical one: this project exists to learn
advanced C++, and the inner workings of a serializer (endianness,
integer width selection, framing, bounds checking) are precisely the
knowledge the unit wants; a library would have made that part of the
project a black box. Second, the scale: the protocol has about fifteen
messages, the whole encoder/decoder is a few hundred lines — at this
size, a schema toolchain (`flatc`/`protoc`, generated code, a second
build step) would have added more complexity than it removed. Third,
control: building it allowed tailoring the architecture exactly as
wanted — a protocol-specific 10-byte header (magic, version, opcode,
sequence, payload size), deliberately narrow integer types, no metadata
on the wire — so every byte in the 1200-byte MTU budget is there on
purpose, and a message that does not consume its payload exactly is
rejected instead of misread. The trade-off is explicit: were the
protocol to grow into dozens of messages maintained by several people,
a schema-based format would become worth its cost; at the current scale
it is not.

### 2.2 Reliability: Acks over UDP (vs a TCP side-channel)

| Criterion | **Acks over UDP** | TCP side-channel |
|---|---|---|
| Latency of a critical message after a loss | **one retransmit hop, on our schedule** | TCP's congestion control decides (slow retransmit pacing) |
| Head-of-line blocking | **none** (datagrams independent) | a lost segment holds back everything queued behind it |
| Implementation size for 5 message types | **small**: a sequence number, an `Ack` packet, a dedup set, a pending list per session | a second listener, connection state, accept loop, keepalives |
| Operations | **one socket, one port** | two ports to open, forward, and debug |
| Fit with the subject | the in-game UDP requirement stays untouched | tolerable, but requires the "strong justification" the subject warns about |
| Control over the retransmit policy | **ours**: game-shaped timeouts | TCP's, tuned for streams |

**Motivation.** The subject mandates UDP for everything in-game, so the
transport was already there; opening a second TCP connection for a
handful of critical messages would have meant more machinery (a second
listener, connection state, a port to operate) to solve a small problem.
Only five opcodes — entity spawn, entity destroy, player left, level
change and a chat line — really cannot be lost: giving them a sequence number, an `Ack` reply and a
per-session pending list was the fastest and simplest thing that
delivers them reliably, and unlike TCP it keeps full control over the
retransmit timing. TCP's reliability machinery is also its cost for a
real-time game: ordered delivery means head-of-line blocking, and its
congestion-driven retransmit pacing is tuned for streams, not for a few
short messages that need to arrive now — a game that retransmits an
unacknowledged spawn itself does it in game-defined seconds, not in
TCP's backoff. The counterpart is deliberate: what the game sends most
(position updates, every  tick) is left unreliable on purpose — a lost
snapshot is superseded by the next one, so reliability is spent only
where losing a message would actually matter.

### 2.3 Game loop: fixed 60 Hz timestep (vs variable update(dt))

| Criterion | **Fixed timestep (accumulator)** | Variable `update(dt)` |
|---|---|---|
| Same speed on every machine | **guaranteed** — ticks are whole 1/60 s units | a slow frame slows the game itself |
| Client ↔ server alignment | **one shared notion: the tick** — server snapshots per tick, client consumes them per tick | each side drifts to its own frame times |
| Behavior on a long stall | **backlog capped** (0.25 s): the simulation catches up and skips, it never spirals | the bigger `dt`, the more work, the slower — the death spiral |
| Rendering | smooth: render runs per frame, interpolating between ticks (`alpha`) | no interpolation notion |
| Testing / replays | a tick can be given a duration (`step(dt)`) and replayed identically | timing depends on the wall clock |

**Motivation.** Sixty ticks per second is the standard the team is used
to working with, and a standard rate is the easy one: it is a round,
document-friendly number, and everything downstream (the server's
snapshot schedule, the client's animation timings) is expressed against
it. Being *fixed* matters more than the value itself: the client and
the server need to talk about game time, and with a fixed tick they
share one unit — the server simulates per tick and sends per tick, the
client consumes per tick; with variable `dt` each side would drift to
its own frame rate and every exchanged timestamp would need
reinterpreting. It is also the less laggy option in the bad moments:
an overloaded frame does not slow the game down, it produces a bounded
backlog that the accumulator absorbs (capped, so a stall can never turn
into a death spiral), while the display stays smooth because the render
phase interpolates between the last two ticks instead of waiting for
the next one.

## 3. Free choices

### 3.1 Build system: CMake (vs Xmake / Meson)

| Criterion | **CMake** | Xmake | Meson | raw Makefiles |
|---|---|---|---|---|
| Documentation & community | **the de-facto standard** | growing | growing | abundant but legacy |
| Install & run on Linux and Windows | **both, natively** | both | both | not cross-platform by nature |
| Dependency-manager compatibility | **CPM, pybind11, raylib targets are CMake-first** | Conan/vcpkg-ish | wrap files | manual |
| IDE support | **Visual Studio, CLion, clangd all speak it** | partial | partial | per-IDE projects to maintain |
| Coming from hand-written Makefiles | **the natural next step** | a new language | a new language | — |
| Fits the subject (a *generator* is required) | **yes** | yes | yes | **no** (a subject baseline to leave behind) |

**Motivation.** CMake is close to a de-facto standard in the C++ world:
the team already knew of it, documentation is everywhere, and it is
widely used enough that nothing in this project was going to surprise
it — for a six-week project, betting on the known tool is worth more
than a nicer syntax nobody masters yet (Xmake, Meson). It also installs
and works the same way on Linux and Windows out of the box, which is
exactly what this cross-platform project needs, and everything the
project plugs into is CMake-first anyway: CPM (the dependency manager,
see 3.2), pybind11's tooling, raylib's targets, and the IDEs used by
the team. Finally, the team's previous experience was hand-written
Makefiles: CMake is the obvious next step from there — the same mental
model (targets, flags, rules) with a generation layer on top, instead
of an entirely new build language — and writing Makefiles by hand was
not an option regardless, since the subject requires a build system
generator.

### 3.2 Package manager: CPM (vs Conan / vcpkg)

| Criterion | **CPM** | Conan | vcpkg |
|---|---|---|---|
| What must be installed first | **nothing** — a script, bootstrapped at configure | the Conan client + remotes | the vcpkg tool + registry clone |
| Declaration | **plain CMake**, next to the build logic | a recipe/package language + generators | manifest files + toolchain wiring |
| Reproducibility | **pinned git tags** (`GIT_TAG raylib 5.5`) | pinned versions in recipes | pinned baselines in the manifest |
| Fits "self-contained, no copied sources" (subject) | **native**: sources fetched from upstream at configure | yes | yes |
| Setup cost for ~8 dependencies | **minimal** | heavyweight for the count | heavyweight for the count |

**Motivation.** Three reasons. First, zero setup: CPM is a single CMake
script the project bootstraps by itself at configure time — the evaluator
clones the repository and configures, and everything else happens;
Conan and vcpkg both add a tool to install and learn before the very
first build can succeed, which is friction the project does not need.
Second, the pipeline stays full-CMake: dependencies are declared with
`CPMAddPackage` in `cmake/Dependencies.cmake`, in the same language and
file organization as the rest of the build — no second package format,
no separate manifest to keep in sync, nothing outside the CMake mental
model the team already committed to (see 3.1). Third, it satisfies
exactly what the subject asks of a package manager: third-party sources
are fetched from their upstream repositories at configure time and
never copied into the repository — and every dependency is pinned by a
git tag, so a clone always builds the same dependencies, on any
machine, on any day.

The trade-offs are known and accepted: the first configure needs
network access (afterwards `CPM_SOURCE_CACHE` serves everything from
disk), and dependencies are compiled from source rather than downloaded
as prebuilt binaries — the price of not shipping any tool.

### 3.3 Graphics: Raylib (vs SFML / SDL)

| Criterion | **Raylib 5.5** | SFML | SDL |
|---|---|---|---|
| One package covers window + 2D + text + input + audio | **yes, all of it** | yes (its own module set) | no: SDL2 + SDL_image + SDL_ttf + SDL_mixer |
| Positioning | **made for games, prototype-oriented** | a multimedia OOP framework | a low-level platform layer made industrial by Valve |
| API shape | **small, game-shaped calls** (`BeginDrawing`, `DrawTexturePro`) | OOP class interfaces | C API, manual resource lifetimes |
| Team's hands-on history | **experimented with it before the project** | used in past projects | used once |
| Build via CPM | **one source tree, one static library** | fine | several satellite libraries |

**Motivation.** Raylib has everything out of the box: the window, the
2D renderer, text with fonts, the input and the audio all come from one
package — SDL would have meant bolting three satellite libraries on,
each with its own versioning. It is designed for games and very simple
to use, which matters twice here: it fits a six-week project, and its
small call surface hides cleanly behind the engine's `IRenderer`
abstraction — Raylib imposes nothing on the architecture that the ECS
does not ask for. And the choice is not theoretical: the team
experimented with Raylib before committing, and has prior experience
with both alternatives — SFML from past projects, where its thinner
documentation and smaller built-in feature set were already felt, and
SDL once, which came across as just another flavor of the same idea
while adding manual resource management on top. Picking the library
the team had positively verified was therefore the low-risk choice,
not the fashionable one.

### 3.4 Networking library: Asio (vs raw BSD/Winsock sockets)

| Criterion | **Asio (standalone)** | raw OS sockets |
|---|---|---|
| Platform abstraction | **one API; Winsock vs BSD differences hidden** | two socket families to write and test |
| Async demultiplexing | **built-in reactor + callbacks** | a hand-rolled `select()`/`poll()` loop to get right |
| Documentation & community | **mature, extensive** | per-OS man pages, platform quirks undocumented |
| Time left for the rest of the engine | **most of it** | weeks in plumbing |
| Subject fit | one of the two named options | allowed, but then encapsulation is a MUST |

**Motivation.** Asio simplifies the network layer enough to change what
the team could build at all: the socket handling, the buffers, the
asynchronous receive loop — everything a game's network code needs as
plumbing — comes ready-made and event-driven, which freed the project's
time for what actually gets graded: the engine, the protocol, the
gameplay. It also standardizes a lot: the same API, the same behavior
and the same error model everywhere. It is well documented and very
easy to work with — a claim the team can back with usage, since both
the client and the server speak through it. Finally, it is
cross-platform by nature, which is a project requirement: the same
network code compiles against Winsock on Windows and against BSD
sockets on Linux, instead of the platform layer being written twice.
The standalone flavor (no Boost) keeps the dependency tree at one
header-only library, and the choice did not stop the team from applying
the subject's encapsulation clause anyway: asio lives behind
`INetwork`/`UdpSocket` exactly as a raw socket would.

### 3.5 Scripting: embedded Python via pybind11 (vs Lua / AngelScript)

| Criterion | **Python (pybind11)** | Lua (sol2) | AngelScript |
|---|---|---|---|
| Team learning curve | **none — the whole team already writes it** | a new language for everyone | a new language for everyone |
| C++ bridge maturity | **pybind11, the industry-standard binding layer** | sol2 or the raw C stack | its own C++ API |
| Documentation & ecosystem | **extensive, battle-tested stdlib** | small stdlib, game-specific docs | niche |
| Fit for "people with limited dev skills" (subject) | **what a student already knows** | another syntax to learn first | another syntax to learn first |
| Weight of the embedded runtime | interpreter + GIL — **heavy, knowingly accepted** | a few hundred KB, featherweight | light |
| Industry convention | common in tooling, rare in gameplay loops | the game default (subject's suggestion) | rare |

**Motivation.** The subject suggests Lua, and Lua is indeed the industry
norm for gameplay scripting. The team still chose Python, and the
reason is disarmingly simple: everyone already writes it. Learning a
whole new language to script a six-week project makes no sense when the
language the entire team thinks in is sitting right there — the same
argument applies to the "designers with limited development skills"
the subject targets: for EPITECH teammates, Python is the language they
*do* know, Lua would be another thing to learn before writing a single
behavior. Python is also greatly documented, with a rich ecosystem,
and pybind11 is the mature, documented way to bind it to C++ — the
exposed surface (the `engine`, `rtype` and `game` modules) reads like
ordinary Python, so writing a gameplay rule means dropping a `.py`
file in `scripts/` and restarting, no recompilation.

The cost is real and accepted knowingly: an embedded CPython is a
heavyweight runtime — interpreter, standard library, and the GIL —
where Lua embeds in a few hundred kilobytes. For a school project
running a handful of scripted systems, the weight is irrelevant. The
choice is load-bearing on purpose: every rule of the game lives in
`scripts/`, so the server always embeds Python, and
`RTYPE_BUILD_SCRIPTING=OFF` only exists to build the client alone on a
machine without the Python headers.

### 3.6 Entity storage: custom ECS (vs EnTT / classic OOP)

| Criterion | **Custom ECS** | EnTT | classic OOP |
|---|---|---|---|
| Fits "an engine of your own design" (subject) | **the requirement, answered natively** | the core of the engine, borrowed | yes but weak |
| Extensibility: adding gameplay | **new components + new systems, nothing else changes** | same | new subclasses, hierarchies deepen |
| Structure | **composition, flat systems** | composition | inheritance trees, `dynamic_cast` |
| Network identity model | **ours**: server-imposed ids, generation handles — the registry *is* the protocol's identity | registry-owned, would need wrapping | no notion |
| Scripting surface | **the registry's API is ours to expose** to Python | expose EnTT's internals instead | easy but coupled |
| Learning (this is the unit) | **SparseArray, type erasure, generations — the lesson itself** | using a library | little |
| Performance maturity | honest: simple, no group optimizations | the fast, battle-tested one | slow (`dynamic_cast`) |

**Motivation.** The subject requires "an engine of your own design",
and the entity storage is the engine's heart — taking EnTT would have
answered that requirement with a borrowed core. So the team built the
ECS, and the architecture itself is the second reason: ECS provides a
clean arborescence — entities are plain ids, behavior comes from
components, systems iterate what they need — where the classic OOP
design would have grown an inheritance tree of `GameObject` subclasses
that all know about each other. Adding content is data, not surgery:
a new gameplay element is a set of new components and a new system,
and nothing existing changes, which is what makes the engine
extensible enough to absorb the late features of this project (and the
subject's own extensibility requirement, 3.5). The third reason is the
unit itself: this is an Advanced C++ project, and building the
`SparseArray`, the type-erased component arrays and the generation
handles — instead of importing them — is precisely the exercise. Two
consequences of owning it then came for free: the network identity
model (the server imposes entity ids, stale handles are detected
instead of dangling) is the registry's own, and exposing it to the
Python scripts (3.5) was a matter of exposing our own API rather than
shaping a third party's internals.

### 3.7 Storage: JSON files (vs SQLite / binary blobs)

| Criterion | **JSON files (nlohmann)** | SQLite | raw binary blob |
|---|---|---|---|
| Persistence | **plain files, nothing to install or run** | a database file + its engine | plain files |
| Reliability | simple writes; **known trade-off: no transactions** | ACID, the strong answer | corruption is silent |
| Storage constraints | a few KB per account: negligible | made for large/contended data | smallest |
| Hand-editing during development | **yes, by hand, trivially** | needs a DB shell | no |
| Marginal dependency | **none: nlohmann is already in the build** (entity templates) | a new binary dependency | none |
| Fit for the project's scale — a handful of accounts, some entity templates | **exact** | overweight | under-featured |

**Motivation.** The project is simply not at a scale where a database
earns its keep: the server stores a handful of accounts, and the
gameplay data is a set of entity templates — for that volume, JSON files
are the easy way to store things. The format is human-readable and can
be written by hand easily, which is not a cosmetic property during
development: a template or an account can be inspected and fixed with a
text editor, no shell, no dump tool. And it is easy to work with —
nlohmann-json is already part of the build for the entity templates, so
the account store and the settings reuse the existing machinery with
zero marginal dependency. The honest trade-off is reliability: plain
file writes are not transactional — a crash at the wrong moment can
leave a file truncated — which is acceptable here because the data is
small, rebuildable, and per-machine; if accounts were a commercial
matter, the grid's answer would be SQLite.

### 3.8 Tests: hand-rolled CHECK harness (vs GoogleTest / Catch2)

| Criterion | **Own `CHECK` harness** | GoogleTest | Catch2 |
|---|---|---|---|
| New dependency | **none** | a framework to fetch and build | header-only, still a dependency |
| Learning cost | **nothing to learn** | fixtures, matchers, macros, conventions | still its own idioms |
| What the suite actually needs (about forty test programs, assertions + `main`) | **covered, entirely** | far beyond need | beyond need |
| Test runner | **CTest, for free** — the part not hand-rolled | its own runner to learn | its own runner |
| Full transparency | **a few dozen readable lines** | a framework | a framework |
| Ceiling (death tests, filters, mocking) | honest — none of that | all of it | most of it |

**Motivation.** The team's position on testing is simple: *tests are a
means, not a feature*. The suite exists to catch regressions in the
engine and the game — about forty small programs, a `CHECK` macro, a `main` each — and a
hand-rolled harness covers exactly that, with nothing to install and
nothing to learn. A big framework would have brought death tests,
filters and a mocking ecosystem that this suite will never use, at the
price of attention the project preferred to spend on the engine and
the protocol. The one part *not* hand-rolled is the runner: CTest
drives the suite, wires it to CMake and CI, and provides the pass/fail
reporting — the exact split being: bought where it saves time
(execution machinery), built where it is trivial (assertions). The
costs are known: no death tests, no fancy filtering, no mocking
library; should the suite grow to hundreds of cases with shared
fixtures, that ceiling would justify revisiting the choice.

### 3.9 Documentation: Sphinx over Doxygen (vs Doxygen alone / GitBook)
| Criterion | **Sphinx, Doxygen as a backend** | Doxygen alone | GitBook |
|---|---|---|---|
| Subject's bar (interlinked searchable site, *more* than an API dump) | **exactly it — the subject names Sphinx** | explicitly rejected by the subject | yes, but code is elsewhere |
| One single place for guides + API | **yes: one site, one navigation, one search bar** | two disjoint outputs | docs live in a second tool |
| Hand-written pages | **markdown in the repository**, next to the code they document | comments only | markdown in a book repo |
| Reviewed / versioned with the code | **yes, same PR** | comments only, nothing above | separate sync burden |
| API extraction from `/** */` comments | **yes, via Doxygen — as a backend** | its core feature | none |
| Toolchain cost | honest: the heaviest doc pipeline to maintain | low | low |

**Motivation.** The team actually started with plain Doxygen — and hit
its limit immediately: it produces the API reference, but the written
documentation would have lived somewhere else, *splitting the docs in
two*, disconnected outputs. The fix became the choice: keep Doxygen,
but only to *parse* the code comments, and make Sphinx the single
site. The subject recommends exactly this direction — it names Sphinx
among its examples and states outright that a Doxygen dump alone is
not a real documentation — and Sphinx also provides the nice UI the
team wanted for the hand-written pages: the guides (architecture,
networking, scripting tutorial, troubleshooting...) are written in
markdown, themed once, with navigation and a search bar over both
worlds. With Breathe/Exhale gluing the Doxygen XML into the Sphinx
build, everything ends **at the same place**: a tutorial can link an
API symbol, the protocol table links the RFC, and a documentation fix
is a commit in the same pull request as the code it documents. The
cost is acknowledged: this is the most complex piece of tooling in the
project (a pinned Python environment, glue extensions, a CMake target
to orchestrate it) — the price of one documentation instead of two.

## 4. Algorithms and data structures

### 4.1 Component storage: sparse arrays and generation handles (vs packed arrays / archetypes)

| Criterion | **Sparse array per component + generations** | Packed (dense) arrays + index map | Archetypes (EnTT groups, Unity DOTS) |
|---|---|---|---|
| Lookup of a component of an entity | **O(1): the entity id is the index** | O(1) through the map, one more indirection | O(1) through the archetype table |
| Add / remove a component | **O(1), nothing moves** | O(1) swap-and-pop | moves the entity to another archetype |
| Iteration over one component | skips empty slots | **contiguous, the fastest** | **contiguous** |
| Server-imposed ids (the network) | **direct: the server's id is the slot** | needs a translation table | needs a translation table |
| Stale handle detection | **generation counter per slot** | same technique | same technique |
| Code size | **small** | medium | large |

**Motivation.** A room holds at most a few hundred entities, so the
memory holes of a sparse array cost nothing measurable, while its main
property is exactly what the network needs: the id the server gives an
entity is its index on every client, so `EntityUpdate` applies a
position with one array access, no lookup table. Each slot carries a
generation, incremented when the entity dies: a handle kept by a script
or a system after the death no longer resolves, instead of silently
pointing at the next entity created in the same slot. Packed arrays or
archetypes iterate faster, which matters with tens of thousands of
entities; at this scale the simpler structure wins.

### 4.2 Collision detection: all pairs filtered by layers (vs a uniform grid / sweep and prune / quadtree)

| Criterion | **All pairs, layer matrix first, then AABB** | Uniform grid | Sweep and prune | Quadtree |
|---|---|---|---|---|
| Cost per tick, n bodies | O(n²) cheap tests | **about O(n)** | O(n log n), less when sorted | O(n log n) |
| With ~150 bodies in a room | **~11,000 pair tests: well under a millisecond** | faster, not measurably here | same | same |
| Correctness risk | **none: every pair is seen** | cell size vs big bodies (bosses, maps) | sorting and update bugs | rebuild or update each tick |
| Big bodies (a boss, the map) | **no special case** | span many cells | fine | sit at the root |
| Code | **a double loop and a set of allowed layer pairs** | a grid to fill each tick | sorted lists to maintain | a tree to maintain |

**Motivation.** The `CollisionSystem` checks every pair of bodies, but
first asks a set of allowed layer pairs (read from the `collisions` of
`entities.json`): a pair of monsters, or two missiles, is rejected by
one lookup before any geometry. The remaining tests are axis-aligned
box overlaps, four comparisons each. A room never holds more than a few
hundred bodies, and the profiler (F3) shows the system far below the
budget of a 60 Hz tick, so a broad phase would add code and bugs (the
bosses and the stage maps are far bigger than any grid cell) for no
visible gain. The walls of a map are not bodies: they are rectangles
extracted once, offline, from the map image (`utils/stage_walls.py`),
and only the scripts that need them test against them. Past a thousand
bodies, a uniform grid would be the first step.

### 4.3 Smoothness on the client: interpolation with a delay (vs extrapolation / client-side prediction)

| Criterion | **Interpolation between snapshots, 2 snapshots behind** | Extrapolation (dead reckoning) | Client-side prediction + reconciliation |
|---|---|---|---|
| What the player sees | **positions the server really had** | guesses, corrected by jumps | own ship instant, others interpolated |
| Added latency | 67 ms of display delay (2 snapshots at 30 Hz) | **none** | **none for the own ship** |
| Behavior on a lost snapshot | **covered by the delay; bounded extrapolation after** | keeps guessing | same as interpolation |
| Monsters with sharp turns (patterns, bosses) | **exact** | overshoots then snaps | n/a |
| Complexity | **a clock and two snapshots per entity** | low | high: rewind and replay the inputs |

**Motivation.** The server sends the world 30 times per second; the
client draws it at the frame rate of the screen. The `InterpolationClock`
runs the display two snapshots behind the newest one, so there is
almost always a snapshot before and after the displayed time, and each
entity is drawn between the two positions the server really computed.
The clock catches up gently (a few percent of the gap per frame) and
jumps only when it is far behind, so a late packet does not shake the
picture. When a snapshot is missing, the position is extrapolated for
at most two snapshots, then stops. Prediction would remove the delay on
the player's own ship, at the price of replaying inputs after each
correction; for a cooperative shooter with 67 ms of delay, the team
kept the simpler, always-correct solution.

### 4.4 Duplicated and late packets: last-sequence filter (vs a bitmask window / no filter)

| Criterion | **Last sequence + "keep older" per message** | Sliding bitmask window (32 or 64 packets) | No filter |
|---|---|---|---|
| Duplicates dropped | yes, the last one; reliable messages also by id | **yes, all within the window** | no |
| Late state (an old position) | **dropped: replaced by a newer one** | dropped | applied: the entity jumps back |
| Late event (a chat line, a spawn) | **kept** | kept | kept |
| Sequence wrap-around (u32) | **handled** (`isNewerSequence`) | handled | n/a |
| State per session | **one u32** | u32 + a 64-bit mask | none |

**Motivation.** UDP may deliver a datagram twice, late or not at all.
For states (positions, inputs), only the newest matters, so anything
older than the last accepted sequence is dropped; for events, an older
packet is still news and is kept. The reliable messages carry
their own id, acknowledged and remembered by the receiver, so a
retransmitted spawn is never applied twice. A bitmask window would also
catch a duplicate of an older packet, which this protocol does not
need: states are idempotent and events are deduplicated by id.

### 4.5 Content selection: weighted random draws (vs fixed scripts / uniform draws)

The waves pick their monsters with weights (`wave_system.py`: the
`weight` of each monster, unlocked from a given wave), and a killed
monster drops an item with a chance and weighted items (`game.json`
`bonus`): a designer tunes the mix with numbers, and every game differs.
Uniform draws would give every monster the same frequency; fully
scripted waves (as the bosses and the player levels are) give no
replay value. The rules of a room scale these numbers
([game rules](game_rules.md)).

## 5. Security

### 5.1 Threats and what the server does

| Threat | Mitigation | Known limit |
|---|---|---|
| Malformed or hostile packets (crash, overflow, huge allocation) | every read is bounds-checked (`BinaryReader`), counts are checked against `MAX_*` and against the payload before any allocation, a payload must be read exactly (`expectEnd()`), every `ProtocolError` is caught: the packet is dropped | none known; covered by the protocol tests |
| A client cheating on the game | **authoritative server**: a client only sends its keys; positions, hits, scores, lives, items are computed by the server | a modified client can still play perfectly with its keys (aimbot-like help) |
| Flooding by a seated client | at most `MAX_PACKETS_PER_SECOND` (215) per client, the rest dropped and logged | an endpoint that is not seated is not limited (RFC, section 11) |
| Using another player's session | the token of a login is random, bound to the endpoint that logged in, and expires after 30 s if no seat is taken | the token generator (`mt19937_64` seeded by `random_device`) is fast, not cryptographic |
| Stolen account database | passwords stored as SHA-256 of a random 16-byte salt + the password, never in clear | SHA-256 is fast: an offline brute force is cheaper than with bcrypt or Argon2 (5.2) |
| Eavesdropping on the network | — | **nothing is encrypted**: the password of a login travels in clear over UDP; fine on a LAN, a public server would need a key exchange (DTLS) |
| An account abusing others | admins can kick and ban from the console; bans are checked at login | — |
| Cheats (`/cheat`) | allowed only for accounts flagged `admin` in the database, checked by the server | — |
| Values chosen by a client (room rules, level, room id) | checked against the server's own lists: a wrong rule value becomes its default, a wrong level or room is refused | — |
| Code sent by a client | none can be: the Python scripts are read from the server's disk only | a server admin can run any script, by design |
| Corrupted save files after a crash | the account database is written to a `.tmp` file, then renamed over the old one | no backup of older versions |

### 5.2 Password storage: salted SHA-256 (vs bcrypt / Argon2)

| Criterion | **Salted SHA-256 (picosha2)** | bcrypt | Argon2id |
|---|---|---|---|
| Resists rainbow tables | **yes (per-account salt)** | yes | yes |
| Cost of an offline brute force | low: GPUs compute billions per second | **tunable work factor** | **tunable time and memory** |
| Dependency | **header-only, nothing to install** | a C library | a C library |
| Cross-platform build (Linux + Windows) | **trivial** | one more package | one more package |

**Motivation.** The accounts protect a game, not payments, and the
server runs on a LAN or a small VPS: the team chose the dependency-free
option and kept the essential properties (no password in clear, a
salt per account so two equal passwords give different hashes, no
precomputed tables). The trade-off is stated: if the database leaked,
weak passwords would fall faster than with a slow hash. Switching to
Argon2id only changes `AccountStore::hash()` and the stored format, and
would come first, together with encrypting the login, before running a
public server.
