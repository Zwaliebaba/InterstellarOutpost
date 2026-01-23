# InterstellarOutpost Copilot Brief

## Architecture Overview
Solution has two main projects:
- **InterstellarOutpost/** – Gameplay logic, UI, AI, scripting, and game-specific systems
- **Neuron/** – Engine layer: DirectX rendering, audio (QMixer), input, networking, widget system

### Startup & Game Loop
1. `WinMain.cpp`: Entry point → `frameInitialize()` → `systemInitialize()` → main loop
2. `Init.cpp`: Staged initialization (`stageOneInitialize` → `stageTwoInitialize` → `stageThreeInitialize`)
3. `Loop.cpp`: Per-frame `gameLoop()` drives rendering, AI updates, scripts, and input
4. Each init stage has a **matching shutdown** – always add cleanup alongside new allocations

### Game State Machine
States defined in [WinMain.h](InterstellarOutpost/WinMain.h): `GS_TITLE_SCREEN`, `GS_MISSION_SCREEN`, `GS_NORMAL`, `GS_VIDEO_MODE`, `GS_SAVEGAMELOAD`
- Transitions occur via `SetGameMode()`; frontend vs in-game logic branches on `gameStatus`

## Object Model
All game entities inherit from `BASE_OBJECT` ([Base.h](InterstellarOutpost/Base.h)):
```cpp
struct BASE_OBJECT { OBJECT_TYPE type; UDWORD id; UWORD x,y,z; ... };
```
- Types: `OBJ_DROID`, `OBJ_STRUCTURE`, `OBJ_FEATURE`, `OBJ_BULLET`, `OBJ_TARGET`
- Per-player linked lists: `apsDroidLists[player]`, `apsStructLists[player]`, `apsFeatureLists[player]`
- Type-specific data in `DroidDef.h`, `StructureDef.h`, `FeatureDef.h`

## Memory Management (Critical)
**Never use raw `new`/`delete`** – use block heap system:
```cpp
memSetBlockHeap(psGameHeap);   // or psMissionHeap, psMapHeap
void* p = MALLOC(size);
FREE(p);
memSetBlockHeap(nullptr);      // restore default
```
- Heaps created in `systemInitialize()`: `psGameHeap` (2MB), `psMapHeap` (1MB), `psMissionHeap` (2MB)
- Each init stage resets its heap on shutdown (`BLOCK_RESET`, `BLOCK_DESTROY`)

## Graphics System (DirectX 9)

### New Unified Architecture (Phase 4 Complete)
```
┌─────────────────────────────────────────────────────────────┐
│                    Game Code (InterstellarOutpost)          │
│              Display3D.cpp, HCI.cpp, Radar.cpp, etc.        │
└────────────────────────┬────────────────────────────────────┘
                         │ calls Renderer::* or legacy pie_*/iV_*
┌────────────────────────▼────────────────────────────────────┐
│              Renderer.h / Renderer.cpp (Facade)             │
│  Renderer::BeginFrame(), EndFrame(), Draw*(), Get*()        │
└───────────┬─────────────────────────────────┬───────────────┘
            │                                 │
┌───────────▼───────────┐       ┌─────────────▼───────────────┐
│   DX9Context.h/.cpp   │       │   TextureManager.h/.cpp     │
│  Device management    │       │   Texture loading/binding   │
│  Render states        │       │   Memory management         │
│  Mode initialization  │       └─────────────────────────────┘
└───────────┬───────────┘
            │
┌───────────▼─────────────────────────────────────────────────┐
│              Low-Level Implementation                       │
│  Screen.cpp (device), D3drender.cpp (draw), pieState.cpp    │
│  dx6TexMan.cpp (textures), Tex.cpp (loading)                │
└─────────────────────────────────────────────────────────────┘
```

### Key Rendering Files
| File | Purpose |
|------|---------|
| `Neuron/Renderer.h/.cpp` | **New unified API** - use `Renderer::BeginFrame()`, `Renderer::DrawLine()`, etc. |
| `Neuron/DX9Context.h/.cpp` | Device lifecycle, render states, mode init (consolidated from D3dmode.cpp) |
| `Neuron/TextureManager.h/.cpp` | Texture loading, binding, memory management |
| `Neuron/RenderTypes.h` | Simplified types: `BlendMode`, `DepthMode`, `RenderVertex`, `RenderColor` |
| `Neuron/Screen.cpp` | DX9 device creation, present, swap chain |
| `Neuron/D3drender.cpp` | Low-level DX9 draw calls, state management |
| `Neuron/pieState.cpp` | Render state abstraction (fog, depth, blend modes) |
| `Neuron/Piedraw.cpp` | 3D shape rendering via `pie_Draw3DShape()` |
| `Neuron/pieBlitFunc.cpp` | 2D blitting for UI/radar |

### Using the New Renderer API
```cpp
#include "Renderer.h"

// In game loop:
Renderer::BeginFrame();
Renderer::DrawLine(0, 0, 100, 100, COL_WHITE);
Renderer::Draw3DShape(shape, frame, team, color, specular, flags, flagData);
Renderer::EndFrame();
Renderer::Present(ClearMode::Black);
```

### Legacy Compatibility
The old `iV_*` and `pie_*` functions still work through macro chains:
- `iV_Line()` → `pie_Line()` → actual implementation
- `pie_GlobalRenderBegin()` → `DX9Context::BeginRender()`

### Render Mode Constants
```cpp
REND_D3D_HAL    // Primary mode - hardware accelerated
REND_D3D_REF    // Fallback - reference rasterizer
// REND_GLIDE_3DFX is obsolete (3dfx Glide removed)
```

## Resource Loading
Assets load through WRF pack system:
```cpp
resLoad("filename.wrf", 0, DisplayBuffer, displayBufferSize);
resGetData("TYPE", "name");  // e.g., resGetData("IMG", "frend.img")
```
- `DisplayBuffer` is a scratch buffer allocated in `systemInitialize()`
- Data callbacks registered in `Data.cpp` via `dataInitLoadFuncs()`

## Build & Debug
```powershell
msbuild InterstellarOutpost.sln /p:Configuration=Debug /p:Platform=x86
```
- Links: `Lib/QMixer.lib`, DirectX SDK under `DX9/Include` and `DX9/Lib`
- Working directory set via `FileSys::SetHomeDirectory()` relative to executable
- Debug output: `DBPRINTF(("format", args))`, `DBERROR(("msg"))` – see [LegacyDebug.h](Neuron/LegacyDebug.h)
- Assertions: `ASSERT(cond, "msg")`, `ASSERT_TEXT(cond, "fmt", ...)`

## Key Subsystems
| System | Entry Points | Notes |
|--------|--------------|-------|
| AI | `AI.cpp`, `CmdDroid.cpp`, `Group.cpp` | Droid orders, commander hierarchy |
| Pathfinding | `AStar.cpp`, `FPath.cpp`, `Gateway.cpp` | Gateway-based routing |
| Scripts | `LexYacc/`, `Script*.cpp`, `ScriptVals*.cpp` | Compiled campaign scripts |
| Missions | `Mission.cpp`, `Levels.cpp` | Level loading, objectives |
| UI/HUD | `HCI.cpp`, `Display.cpp`, `Radar.cpp` | Widget-based interface |
| Multiplayer | `Multi*.cpp`, `Neuron/Net*.cpp` | DirectPlay networking |

## Code Conventions
- Use `BOOL`/`TRUE`/`FALSE` (not `bool`), `UDWORD`/`SDWORD`/`UWORD`/`SWORD` for sizes
- Function naming: `moduleAction()` pattern (e.g., `droidInit()`, `projShutdown()`)
- Header guards: `#ifndef _filename_h` / `#define _filename_h`
- Always pair init/shutdown calls; check return values with early `return FALSE`
