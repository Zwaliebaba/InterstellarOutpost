# ADR-004 — Six libraries, split by layer and by side

**Status:** accepted, 2026-12-12. Replaces the project table, edges, filters and header registry of ADR-003; the rest of ADR-003 (the solution file, the build settings, the sprite bake) stands.

## Context

The owner settled that Interstellar Outpost is an **MMO** (`Design/Design.md`). For now the executable is both client and server, but the server will move out, and it can only move out cleanly if no server code ever came to depend on client code. ADR-003's two libraries mixed the two: `Game` held the ship simulation the server must own next to the camera and starfield only a client has, and `Engine` held the window and the renderer next to projection maths a server needs too.

The owner named the libraries and chose two namespaces, `Neuron` for the engine and `Game` for the game, over one namespace per library.

## Decision

| Project | Type | Side | Namespace | Holds |
|---|---|---|---|---|
| `NeuronCore` | static library | shared | `Neuron` | Projection, directions, JSON, the byte writer and reader, `Transport` and `LoopbackTransport`, `TickClock`, and `WindowsHeaders.h`, the one owner of the Windows macros |
| `NeuronClient` | static library | client | `Neuron` | Window, keyboard, device, swap chain, renderer and shaders, DDS and sprite sheets, animation timing, draw order |
| `NeuronServer` | static library | server | `Neuron` | `ConnectionTable`: every client connection, polled once a tick |
| `GameCommon` | static library | shared | `Game` | Flight tuning, ship flight and blocking, the station field, the flight protocol |
| `GameLogic` | static library | server | `Game` | `FlightServer`, the authoritative simulation |
| `GameApp` | static library | client | `Game` | Input mapping, `FlightClient`, engine animation, camera, starfield, footprint slices, the flight scene |
| `InterstellarOutpost` | Windows application | both | — | `Main.cpp`: the window, the loop that ticks server and client, error reporting |
| `Tests/<Library>Tests` | native unit test DLL, one per library | — | `<Library>Tests` | Tests of that library |

- **Edges.** `NeuronClient` and `NeuronServer` reference `NeuronCore`. `GameCommon` references `NeuronCore`. `GameApp` references `GameCommon` and `NeuronClient`; `GameLogic` references `GameCommon` and `NeuronServer`. The executable references all six. Each test project references its library and everything that library builds on.
- **The rule the edges keep:** a client library (`*Client`, `*App`) and a server library (`*Server`, `*Logic`) never reference each other, a shared library (`*Core`, `*Common`) references neither side, and no `Neuron*` library references a `Game*` one. `Build/CheckProjectFiles.py` reads layer and side from the name and fails the build on a crossing, which is why the names are a convention and not a label.
- **Where the MVP's code went.** What a server needs to run flight went to the shared libraries: projection and directions to `NeuronCore`, ship flight, tuning and the station placements to `GameCommon`. What reads art or draws went to the client: the sprite readers and renderer to `NeuronClient`, the footprint-slice reader (split out of the station field, because it reads art) and the presentation code to `GameApp`.
- **Test projects live under `Tests/`**, in a `Tests` folder of the solution. `.clang-tidy`'s header registry names the seven non-test projects and covers `Tests/<Name>Tests/`.
- **Precompiled headers.** `NeuronCore`, `NeuronServer`, `GameCommon` and `GameLogic` include only the standard library in theirs; `NeuronClient`, `GameApp` and the executable also include `WindowsHeaders.h` and Direct3D.
- **Filters** stay functional: `Network`, `Serialization`, `Time` and `Simulation` join the existing names.

## What this forecloses

- **Client code in the server, by accident.** A `GameLogic` file cannot include a `GameApp` header: the include path does not reach it, and adding the reference fails the build-shape check.
- **The namespace as the boundary.** `Neuron::Window` and `Neuron::ConnectionTable` share a namespace, so a reader cannot tell the side from a qualified name. The project references hold the boundary instead.
- **A test project beside its library.** Tests are under `Tests/` and nowhere else.

## Left open

- **The server executable.** When it is split out it is a new project referencing `GameLogic` and what it builds on, and the client executable drops `NeuronServer` and `GameLogic`.
