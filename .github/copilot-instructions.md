# InterstellarOutpost Copilot Brief

## Architecture Overview
Two-project solution:
- **InterstellarOutpost/** – Gameplay: AI, scripting, UI screens, game objects
- **Neuron/** – Engine: rendering, audio, input, widgets, networking

### Game Loop Flow
1. `WinMain.cpp` → `frameInitialize()` → `systemInitialize()` → main loop
2. `Init.cpp`: Three-stage init (`stageOneInitialize` → `stageTwoInitialize` → `stageThreeInitialize`)
3. `Loop.cpp`: `gameLoop()` per frame – updates droids, structures, scripts, rendering
4. **Every init has a matching shutdown** – add cleanup when adding allocations

### Game States
`WinMain.h` defines: `GS_TITLE_SCREEN`, `GS_MISSION_SCREEN`, `GS_NORMAL`, `GS_VIDEO_MODE`, `GS_SAVEGAMELOAD`
- Use `SetGameMode()` for transitions; check `gameStatus` for frontend vs gameplay branches

## Object Model
All entities inherit `BASE_OBJECT` via macros in `Base.h` (types: `OBJ_DROID`,
`OBJ_STRUCTURE`, `OBJ_FEATURE`, `OBJ_BULLET`, `OBJ_TARGET`).

Per-player object storage is `ObjectList<T>` (declared in `ObjMem.h`, defined in
`Base.h`). It is an owning container backed by
`std::list<std::unique_ptr<T>>` — the old intrusive `psNext`/`psPrev` linked
lists are gone. Iteration yields raw non-owning `T*`:
```cpp
for (DROID* psCurr : apsDroidLists[player]) { ... }
for (STRUCTURE* psStruct : apsStructLists[player]) { ... }
```
Ownership crosses the add/detach boundary as a raw pointer: `detach()` hands a
pointer back unowned, `addFront()` adopts one.

## Memory Management
The legacy allocator layer is gone. There is no `MALLOC`/`FREE` macro, no
`Mem.h`, no block heap, and no custom containers (`HASHTABLE`, `QUEUE`,
`PTRLIST`, `TREAP` were all deleted — use the STL).

### Already modern
- **Game objects**: `DROID`, `STRUCTURE`, `FEATURE`, `FLAG_POSITION` are owned
  by `ObjectList<T>` (`std::list<std::unique_ptr<T>>`); allocate with the `NEW`
  macro (Debug: tracks file/line; Release: plain `new`).
- **Supporting objects**: `DROID_GROUP`, `FORMATION` use `new(std::nothrow)` /
  `delete`.
- **Stats arrays**: `asBodyStats`, `asWeaponStats`, etc. are `std::vector<T>`.
- **String resources**: `StrRes.cpp` uses `std::string` / `std::unordered_map`
  (the lex/yacc `StrRes` grammar was replaced by JSON).

### Still raw `malloc` (do not rely on, convert opportunistically)
- Mission pointer-swap globals: `psMapTiles` / `aMapLinePoints` in `Map.cpp`.
- Zone array-of-arrays in `Gateway.cpp` (`aZoneReachable`, `apRLEZones`,
  `apEquivZones`).

### New code guidelines
```cpp
// ✅ PREFERRED for new code:
auto buffer = std::vector<uint8_t>(size);
std::vector<WEAPON_STATS> weapons;
auto thing = std::make_unique<Thing>();

// ⚠️ ACCEPTABLE for game objects (existing pattern):
DROID* psDroid = NEW DROID();
delete psDroid;        // or hand ownership to an ObjectList

// ❌ AVOID:
void* p = malloc(size);
free(p);
```

## Types & Conventions
The codebase uses standard `<cstdint>` types and `bool` directly. The legacy
`BOOL`/`TRUE`/`FALSE` and `UDWORD`/`SDWORD`/`UWORD`/`SWORD` aliases — and the
`Neuron/types.h` header that defined them — have been **removed**. Use
`bool`/`true`/`false` and `uint32_t`/`int32_t`/`uint16_t`/`int16_t`. The Windows
API still uses `BOOL` at its own boundary; that is expected.

Naming: `moduleAction()` – e.g., `droidUpdate()`, `structureShutdown()`,
`fpathInitialize()`. Headers use `#pragma once`.

## Rendering
**Two layers exist. Know which one you are touching.**

- **DX9 (current, working).** Game code draws through the `Renderer` facade
  (`Renderer.h`), which routes to an `IRenderBackend`. `DX9Backend` is the
  **only** `IRenderBackend` implementation. The 3D world path (`pie_*`,
  `D3drender.cpp`) still talks to the DX9 device directly and does **not** go
  through `IRenderBackend` yet.
  ```cpp
  #include "Renderer.h"
  Renderer::BeginFrame();
  Renderer::DrawLine(0, 0, 100, 100, COL_WHITE);
  Renderer::EndFrame();
  Renderer::Present(ClearMode::Black);
  ```
- **DX12 (migration target).** `Neuron::Graphics::Core` (`GraphicsCore.h`) plus
  `FrameResource`, `DescriptorHeap`, `RootSignature`, `PipelineState`,
  `GpuBuffer`, `d3dx12.h`. The DX12 renderer is being built on **GraphicsCore**,
  not as an `IRenderBackend`. The earlier `DX12Backend` (an `IRenderBackend`
  stub) and its `CreateDX12Backend`/`CreateBestBackend` factories have been
  **deleted** — there is one DX12 effort, and it is GraphicsCore.

The DX9 renderer, the `Renderer` facade, and `IRenderBackend` will all be
retired once the GraphicsCore migration completes. **The phased migration plan
is `dx12-migration.md` at the repo root — consult it before doing renderer
work.**

## Widget System (UI)
Init struct pattern – zero-initialize with `{}` before use:
```cpp
W_FORMINIT sFormInit = {};
sFormInit.formID = PARENT_ID;
sFormInit.id = MY_FORM_ID;
sFormInit.style = WFORM_PLAIN;
sFormInit.x = 100; sFormInit.y = 50;
sFormInit.width = 200; sFormInit.height = 150;
widgAddForm(psWScreen, &sFormInit);
```

## Build
```powershell
msbuild InterstellarOutpost.sln /p:Configuration=Debug /p:Platform=x86
```
Build is **MSBuild / Visual Studio only** (there is no `CMakeLists.txt`). Both
projects have Win32 and x64 configurations; the game currently ships **x86**.
All four configs set `LanguageStandard = stdcpplatest`.
- When editing `.vcxproj` / `.vcxproj.filters`:
  - Preserve valid XML; do not introduce stray text nodes.
  - Before adding a `ClCompile`/`ClInclude` entry, grep the file to confirm it
    is not already present (duplicate items break the project load).

## Debugging
```cpp
DebugTrace("Loading {} entries\n", count);  // std::format-style, single parens
Fatal("Fatal error message");               // fatal, always on
DEBUG_ASSERT(condition, "message");          // assertion, debug builds only
ASSERT(condition, "message");                // assertion
```
`DebugTrace` takes a `std::format` string with `{}` placeholders and **single**
parentheses (the old `DebugTrace((...))` double-paren macro is gone).

## Subsystems & Status
| Area | Key Files | Status | Notes |
|------|-----------|--------|-------|
| **Memory Management** | `ObjMem.cpp`, `Stats.cpp`, `Base.h` | ✅ Mostly done | Objects use `ObjectList<T>`; stats are `std::vector`; a few `malloc` globals remain in `Map.cpp`/`Gateway.cpp` |
| **Containers** | (deleted) | ✅ Done | All custom containers removed — use STL |
| **AI/Orders** | `AI.cpp`, `Order.cpp`, `CmdDroid.cpp` | ✅ Stable | No migration needed |
| **Pathfinding** | `AStar.cpp`, `FPath.cpp`, `Gateway.cpp` | ✅ Stable | — |
| **Scripting** | `LexYacc/Script.*`, `Script*.cpp` | ❌ Legacy | Slated for replacement; don't modernize |
| **Rendering** | `Renderer.*`, `DX9Backend.*`, `GraphicsCore.*` | 🔄 Migrating | DX9 → DX12 (GraphicsCore); see `dx12-migration.md` |
| **Networking** | `NetSystem.cpp`, `NetPlayCompat.cpp` | ✅ Done | WinSock2 UDP transport; DirectPlay removed |
| **String Resources** | `StrRes.cpp` | ✅ Modern | `std::string` / `std::unordered_map` (JSON-backed) |

**Legend**: ✅ Done/Stable | 🔄 In Progress | ❌ Legacy / to be replaced

## Migration Guidelines
When writing **new code**, prefer:
- Modern C++ (`std::unique_ptr`, `std::vector`, `<cstdint>` types, `bool`)
- `#pragma once` for headers
- `GraphicsCore` patterns for new rendering code (see `dx12-migration.md`)
- `NetSystem` (WinSock2) for new networking code
- `winrt::com_ptr<T>` for COM objects and `winrt::check_hresult()` for `HRESULT`
  error handling

When modifying **existing code**, match surrounding style until its subsystem
is migrated.
