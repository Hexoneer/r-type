# Architecture

High-level diagrams of the engine and the game, maintained by hand (dot
sources embedded in this page, rendered by `sphinx.ext.graphviz` at docs
build time). They describe the implemented code; the exhaustive class
reference lives in the [API Reference](api/library_root), and the server
alone has its own guide ([server](server.md)).

## The engine main loop

`Engine` owns the ECS `Registry`, the `Scheduler` and a `FixedTimestep`
(60 Hz simulation). A `Clock` measures real time; the fixed timestep
decides how many simulation ticks are due per frame, and the scheduler
runs every registered `ISystem` in its `Phase`, in order.

```{graphviz}
:align: center
:caption: The Engine main loop (engine/core/)

digraph engine_loop {
    rankdir = LR;
    node [shape = box];

    Engine [label = "Engine\nstep() / run()"];

    subgraph cluster_owned {
        label = "owned by Engine";
        style = rounded;
        Registry;
        Scheduler;
        FixedTimestep [label = "FixedTimestep\n60 Hz"];
    }

    Clock [shape = box, style = filled, fillcolor = lightgrey];
    ISystem [label = "ISystem\nupdate(registry, dt)"];

    Engine -> Registry [label = "owns"];
    Engine -> Scheduler [label = "owns"];
    Engine -> FixedTimestep [label = "owns"];
    Clock -> FixedTimestep [label = "measures"];
    FixedTimestep -> Scheduler [label = "ticks due"];
    Scheduler -> ISystem [label = "per Phase"];
    Registry -> ISystem [label = "read / write"];
}
```

A simulation tick covers the phases `NetReceive → Input → Logic → Physics →
Net → NetSend`; `Render` is a phase of its own, run once per frame
(see `Scheduler.hpp`).

## The Registry: entity and component storage

`EntityHandle` is an index + generation pair (generations make stale
handles detectable after destruction). Component arrays are type-erased
behind `IComponentArray` so the Registry can store one map for all
component types, while typed accessors hand out `SparseArray<T>&`.

```{graphviz}
:align: center
:caption: Registry storage (engine/core/ecs/)

digraph registry {
    rankdir = LR;
    node [shape = box];

    Registry;
    EntityHandle [label = "EntityHandle\nid + generation"];
    Entity [label = "Entity"];
    IComponentArray [label = "IComponentArray\n(type-erased)"];
    ComponentArray [label = "ComponentArray<T>"];
    SparseArray [label = "SparseArray<T>"];
    IComponents [label = "IComponents\n(components derive from it)"];

    Position [shape = box, style = filled, fillcolor = lightgrey,
              label = "Transform2D, Velocity, Life, Gun...\n(engine and game components)"];

    Registry -> EntityHandle [label = "createEntity()"];
    EntityHandle -> Entity [label = "resolves to"];
    Registry -> Entity [label = "_entities"];
    Registry -> IComponentArray [label = "one per component type"];
    IComponentArray -> ComponentArray [label = "impl"];
    ComponentArray -> SparseArray [label = "wraps"];
    SparseArray -> IComponents;
    Position -> IComponents [label = "derive", style = dashed];
}
```

## Engine modules and the game

One module = one static library, declared in `engine/CMakeLists.txt`.
Modules only depend on `core`; the graphical modules additionally bind
Raylib. The engine knows no game: it never includes a file of `games/`, the
actions of the input module are declared by the game, and it builds alone
(`cmake -S engine -B build-engine`). The root `CMakeLists.txt` adds it with
`add_subdirectory(engine)`, then the game code links the modules it needs:
the server has no graphical code at all.

```{graphviz}
:align: center
:caption: Libraries and dependencies

digraph modules {
    rankdir = LR;
    node [shape = box];

    subgraph cluster_engine {
        label = "engine/";
        style = rounded;
        core [label = "core\nECS, time, systems, scenes, events"];
        network [label = "network\nserialization, packets, reliability, UDP (asio)"];
        physics [label = "physics\nAABB, CollisionSystem"];
        render [label = "render\n(raylib)"];
        audio [label = "audio\n(raylib)"];
        input [label = "input\n(raylib)"];
        scripting [label = "scripting\n(pybind11, embedded Python)"];
        ui [label = "ui\nscreens in JSON"];
        ui_scripting [label = "ui_scripting\nPython module ui"];
    }

    subgraph cluster_game {
        label = "games/rtype/";
        style = rounded;
        shared [label = "shared\nR-Type protocol"];
        server [label = "server\nauthoritative"];
        client [label = "client\nraylib window"];
    }

    network -> core;
    physics -> core;
    render -> core;
    audio -> core;
    input -> core;
    ui -> render;
    ui -> input;
    ui_scripting -> ui;
    ui_scripting -> scripting;

    server -> shared;
    server -> network;
    server -> physics;
    server -> scripting [label = "game rules\nin Python"];
    server -> core [label = "links"];

    client -> shared;
    client -> core [label = "links (engine)"];
}
```

The systems talk without knowing each other through the `EventBus` of the
`Engine` (`engine.events()`): `subscribe<T>(handler)` for a type of event,
`publish(event)` to deliver it at once, or `post(event)` (thread-safe) to
deliver it at the next `step()`. The `CollisionSystem` publishes its
`CollisionEvent`s there when given the bus (`publishTo()`).

## The network protocol

Both sides speak the same binary protocol over UDP. The message hierarchy
is flat under `AMessage`: one opcode per message type, little-endian
payloads (see [Network](Network.md)).

```{graphviz}
:align: center
:caption: Messages and the server/client runtime shape

digraph network {
    rankdir = LR;
    node [shape = box];

    subgraph cluster_protocol {
        label = "rtype::protocol (shared)";
        style = rounded;
        Packet [label = "Packet\nheader + payload"];
        PacketHeader [label = "PacketHeader\nmagic, version, opcode"];
        AMessage [label = "AMessage\nserialize / deserialize"];
        ConnectMsg; DisconnectMsg; HeartbeatMsg; ConnectAckMsg;
        PlayerInputMsg [label = "PlayerInputMsg\n(input bitset)"];
        EntitySpawnMsg [label = "EntitySpawnMsg"];
        EntityDestroyMsg [label = "EntityDestroyMsg"];
        PlayerLeftMsg [label = "PlayerLeftMsg"];
        EntityUpdateMsg [label = "EntityUpdateMsg\n(positions)"];
        Others [label = "auth, rooms, chat, voice,\nsettings, scores...\n(see the RFC)"];
    }

    Packet -> PacketHeader [label = "validates"];
    Packet -> AMessage [label = "decode(payload)\nper opcode"];

    AMessage -> ConnectMsg;
    AMessage -> DisconnectMsg;
    AMessage -> HeartbeatMsg;
    AMessage -> ConnectAckMsg;
    AMessage -> PlayerInputMsg;
    AMessage -> EntitySpawnMsg;
    AMessage -> EntityDestroyMsg;
    AMessage -> PlayerLeftMsg;
    AMessage -> EntityUpdateMsg;
    AMessage -> Others;

    subgraph cluster_runtime {
        label = "runtime (both sides)";
        style = rounded;
        UdpSocket [label = "UdpSocket\n(asio, callback)"];
        ThreadSafeQueue [label = "ThreadSafeQueue<T>\nio thread → game thread"];
        NetServer [label = "NetServer / NetClient"];
        NetReceiveSystem [label = "NetReceiveSystem"];
        NetSendSystem [label = "NetSendSystem"];
    }

    NetServer -> UdpSocket [label = "owns"];
    UdpSocket -> ThreadSafeQueue [label = "parsed packets"];
    ThreadSafeQueue -> NetReceiveSystem [label = "drain"];
    NetSendSystem -> UdpSocket [label = "serialize + send"];
}
```

The client mirrors the same shape with `NetClient` and a
`ServerMessage` queue; the server additionally tracks `ClientSession`s
(address, last heartbeat) and times players out.
