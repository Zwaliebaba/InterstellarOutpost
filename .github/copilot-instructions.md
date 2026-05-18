# InterstellarOutpost Copilot Brief

## Solution Layout
Two Visual C++ projects make up the solution:
- **InterstellarOutpost/** – game code, gameplay systems, campaign/frontend, asset deployment
- **Neuron/** – shared engine/runtime code: rendering, audio, input, widgets, networking, file/resource loading

`InterstellarOutpost.vcxproj` references `Neuron.vcxproj`, so engine-facing changes usually begin in `Neuron/` and are consumed from `InterstellarOutpost/`.

## Architecture Overview
### Startup and main loop
The Win32 entry point is `InterstellarOutpost/WinMain.cpp`.

Typical startup flow:
1. `WinMain()` sets the home directory and render defaults
2. `frameInitialize()` creates the window/display path
3. `systemInitialize()` performs broader subsystem startup
4. The outer loop switches on `gameStatus`
5. `frameUpdate()` drives the per-frame loop until quit/restart

Important states in `WinMain.h`: `GS_TITLE_SCREEN`, `GS_MISSION_SCREEN`, `GS_NORMAL`, `GS_VIDEO_MODE`, `GS_SAVEGAMELOAD`.
Use `SetGameMode()` for transitions and check `gameStatus` when code differs between frontend and gameplay.

### Initialization rule
Every init path should have a matching shutdown path. If you add allocations, handles, registrations, or GPU resources, add cleanup in the corresponding shutdown/deinit flow.

## Object Model
Gameplay entities derive from `BASE_OBJECT` in `InterstellarOutpost/Base.h`.
Common object kinds include `OBJ_DROID`, `OBJ_STRUCTURE`, `OBJ_FEATURE`, `OBJ_BULLET`, and `OBJ_TARGET`.

Per-player object storage uses `ObjectList<T>` (declared in `ObjMem.h`, implemented in `Base.h`). It is an owning container backed by `std::list<std::unique_ptr<T>>`.
The old intrusive `psNext`/`psPrev` linked-list pattern is gone.

Iteration yields raw non-owning pointers:
```cpp
for (DROID* psCurr : apsDroidLists[player]) { ... }
for (STRUCTURE* psStruct : apsStructLists[player]) { ... }
```

Ownership handoff rules matter:
- `addFront()` / `addBack()` adopt ownership
- `detach()` returns an unowned raw pointer
- `extract()` returns a `std::unique_ptr<T>`

Do not reintroduce manual linked-list ownership patterns for game objects.

## Memory Management
The legacy allocator/container layer has largely been removed.
There is no active `MALLOC`/`FREE` abstraction, no `Mem.h`, and no custom container layer like `HASHTABLE`, `QUEUE`, `PTRLIST`, or `TREAP`.
Prefer STL and standard ownership types.

### Current patterns
- **Game objects**: owned by `ObjectList<T>`; allocation commonly still uses `NEW`
- **Supporting objects**: often use `new(std::nothrow)` / `delete`
- **Stats and resource tables**: commonly `std::vector<T>`
- **String resources**: JSON-backed, using `std::string` / `std::unordered_map`

### Raw allocation still present
Some legacy raw-allocation islands still exist and should not be copied into new work:
- `Map.cpp` mission pointer-swap globals such as `psMapTiles` / `aMapLinePoints`
- `Gateway.cpp` zone arrays such as `aZoneReachable`, `apRLEZones`, `apEquivZones`

### Preferred style for new code
```cpp
auto buffer = std::vector<uint8_t>(size);
auto thing = std::make_unique<Thing>();
std::vector<WEAPON_STATS> weapons;
```

## Types and Conventions
Use standard C++ types directly:
- `bool`, `true`, `false`
- `uint32_t`, `int32_t`, `uint16_t`, `int16_t`, etc.

Do not reintroduce removed aliases such as `UDWORD`, `SDWORD`, `UWORD`, `SWORD`, `BOOL`, `TRUE`, or `FALSE` except at unavoidable Windows API boundaries.

Naming generally follows `moduleAction()` style such as `droidUpdate()` or `structureShutdown()`.
Headers use `#pragma once`.

For intentionally unused parameters, always annotate them with `[[maybe_unused]]` in the declaration or definition.

```cpp
void screenFlip([[maybe_unused]] bool clearBackBuffer)
```

## Precompiled headers
Both projects use precompiled headers.
- `pch.cpp` creates the PCH
- source files generally include `pch.h` first

When adding new `.cpp` files to either project, match the existing PCH pattern unless there is a strong reason not to.

## Rendering
### Current renderer split
There are still multiple rendering layers in play.

- **DX9 path**: the existing shipping/default path remains tied to the `Renderer` facade and legacy PIE/DX9 world rendering
- **DX12 migration path**: built on `Neuron::Graphics::Core` plus `DX12DrawLayer`

The DX12 work is not an `IRenderBackend` implementation. The old `DX12Backend` direction was abandoned. `GraphicsCore` is the migration target.

Important files include:
- `Neuron/GraphicsCore.*`
- `Neuron/DX12DrawLayer.*`
- `Neuron/Renderer.*`
- `Neuron/Screen.*`
- `dx12-migration.md`

The migration plan in `dx12-migration.md` is authoritative for renderer work. Read it before changing rendering architecture.

### Current DX12 status
The migration is already beyond a simple clear-screen harness.
`dx12-migration.md` currently states that `--renderer=dx12` runs the game under DX12 with the 2D UI on the DX12 path, with continued iteration/debugging still expected.

Do not assume the renderer is either fully DX9-only or fully migrated. Check the current path and keep changes consistent with the active migration phase.

## UI and Widgets
The widget system uses init structs that are typically zero-initialized first.

```cpp
W_FORMINIT sFormInit = {};
sFormInit.formID = PARENT_ID;
sFormInit.id = MY_FORM_ID;
sFormInit.style = WFORM_PLAIN;
sFormInit.x = 100;
sFormInit.y = 50;
sFormInit.width = 200;
sFormInit.height = 150;
widgAddForm(psWScreen, &sFormInit);
```

Frontend/menu work may still pass through older drawing abstractions. Match the subsystem you are in instead of force-converting unrelated code during a focused change.

## Scripting and data
Large portions of campaign and multiplayer content are asset-driven.
Expect gameplay code to interact with:
- `Assets/WRF/`
- `Assets/Script/`
- `Assets/Stats/`
- `Assets/Messages/`
- `Assets/Audio/`
- `Assets/Texpages/`

The scripting/toolchain area is still legacy. Avoid opportunistic modernization there unless the task specifically requires it.

## Build and project system
Build is Visual Studio/MSBuild only. There is no `CMakeLists.txt`.

Key facts from the current project files:
- configurations: `Debug|Win32`, `Debug|x64`, `Release|Win32`, `Release|x64`
- toolset: `v145`
- Windows target platform version: `10.0`
- language standard: `stdcpplatest`
- both projects use precompiled headers

Typical command:
```powershell
msbuild InterstellarOutpost.sln /p:Configuration=Debug /p:Platform=x86
```

The game currently ships primarily as **x86/Win32**. Prefer validating there unless the task specifically targets x64.

### Editing `.vcxproj` / `.vcxproj.filters`
- Preserve valid XML
- Do not add stray text nodes or malformed elements
- Before adding a `ClCompile`, `ClInclude`, `None`, or shader item, confirm it is not already present
- If you add a source/header/shader, update the filters file consistently when needed

## Debugging and diagnostics
Use existing debug helpers and match current call style:
```cpp
DebugTrace("Loading {} entries\n", count);
Fatal("Fatal error message");
DEBUG_ASSERT(condition, "message");
ASSERT(condition, "message");
```

`DebugTrace` uses `std::format`-style `{}` placeholders and single parentheses.
Do not reintroduce the old double-parenthesized macro style.

## Subsystem guidance
| Area | Key files | Guidance |
|------|-----------|----------|
| Memory/Object ownership | `Base.h`, `ObjMem.*`, `Stats.*` | Follow `ObjectList<T>` and STL ownership patterns |
| AI / Orders | `AI.*`, `Order.*`, `CmdDroid.*` | Stable gameplay code; prefer minimal, local changes |
| Pathfinding | `AStar.*`, `FPath.*`, `Gateway.*` | Stable; avoid algorithm churn unless required |
| Rendering | `Renderer.*`, `Screen.*`, `GraphicsCore.*`, `DX12DrawLayer.*` | Read `dx12-migration.md` first |
| Networking | `NetSystem.*`, `NetPlayCompat.*`, `NetPlayStub.*` | Current transport is WinSock2-based, not DirectPlay |
| String resources | `Neuron/StrRes.*` | JSON-backed modernized path |
| Scripting | `Neuron/Script.*`, `InterstellarOutpost/Script*.cpp` | Legacy area; do not modernize casually |

## Practical guidance for changes
When changing code:
- make the smallest change that solves the task
- follow surrounding style in that subsystem
- prefer existing helpers/layers over new abstractions
- keep engine/game boundaries in mind
- avoid unrelated modernization in legacy areas

When writing new code, prefer modern C++ facilities already used in the repo, including STL containers, smart pointers where appropriate, `<cstdint>` types, and `winrt::com_ptr<T>` / `winrt::check_hresult()` for COM/HRESULT work.
