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
States defined in `WinMain.h`: `GS_TITLE_SCREEN`, `GS_MISSION_SCREEN`, `GS_NORMAL`, `GS_VIDEO_MODE`, `GS_SAVEGAMELOAD`
- Transitions occur via `SetGameMode()`; frontend vs in-game logic branches on `gameStatus`

## Object Model
All game entities inherit from `BASE_OBJECT` (`Base.h`):
```cpp
struct BASE_OBJECT { OBJECT_TYPE type; UDWORD id; UWORD x,y,z; ... };
```
- Types: `OBJ_DROID`, `OBJ_STRUCTURE`, `OBJ_FEATURE`, `OBJ_BULLET`, `OBJ_TARGET`
- Per-player linked lists: `apsDroidLists[player]`, `apsStructLists[player]`, `apsFeatureLists[player]`

## Memory Management (Critical)
**Never use raw `new`/`delete`** – use block heap system:
```cpp
memSetBlockHeap(psGameHeap);   // or psMissionHeap, psMapHeap
void* p = MALLOC(size);
FREE(p);
memSetBlockHeap(nullptr);      // restore default
```
Heaps: `psGameHeap` (2MB), `psMapHeap` (1MB), `psMissionHeap` (2MB)

## Graphics System (DirectX 9)

### Architecture
```
Game Code → Renderer.h (facade) → DX9Context / TextureManager → Low-level D3D
```

### Key Files
| File | Purpose |
|------|---------|
| `Renderer.h/.cpp` | **Preferred API** - `Renderer::BeginFrame()`, `DrawLine()`, etc. |
| `DX9Context.h/.cpp` | Device lifecycle, render states, mode init |
| `TextureManager.h/.cpp` | Texture loading/binding |
| `RenderTypes.h` | `BlendMode`, `DepthMode`, `RenderVertex`, `RenderColor` |

### Usage
```cpp
#include "Renderer.h"
Renderer::BeginFrame();
Renderer::DrawLine(0, 0, 100, 100, COL_WHITE);
Renderer::EndFrame();
Renderer::Present(ClearMode::Black);
```

### Legacy Compatibility
Old `iV_*` and `pie_*` functions still work: `iV_Line()` → `pie_Line()` → implementation

## Widget System (UI)
Forms and widgets use init structs pattern:
```cpp
W_FORMINIT sFormInit;
memset(&sFormInit, 0, sizeof(W_FORMINIT));
sFormInit.formID = PARENT_ID;
sFormInit.id = MY_FORM_ID;
sFormInit.style = WFORM_PLAIN;
sFormInit.x = 100; sFormInit.y = 50;
sFormInit.width = 200; sFormInit.height = 150;
widgAddForm(psWScreen, &sFormInit);
```
Widget types: `W_FORM`, `W_BUTTON`, `W_LABEL`, `W_SLIDER`, `W_EDITBOX`

## Resource Loading
WRF pack system:
```cpp
resLoad("wrf\\filename.wrf", blockID, DisplayBuffer, displayBufferSize);
resGetData("IMG", "imagename");  // retrieve loaded resource
```
Callbacks: `resSetLoadCallback()` for loading screen updates

## Build & Debug
```powershell
msbuild InterstellarOutpost.sln /p:Configuration=Debug /p:Platform=x86
```
- **x86 only** - QMixer.lib is 32-bit, no x64 version available
- Debug: `DBPRINTF(("format", args))`, `DBERROR(("msg"))`
- Assertions: `ASSERT(cond, "msg")`, `ASSERT_TEXT(cond, "fmt", ...)`

## Code Conventions
- Types: `BOOL`/`TRUE`/`FALSE`, `UDWORD`/`SDWORD`/`UWORD`/`SWORD` (not `bool`, `int`)
- Naming: `moduleAction()` pattern (e.g., `droidInit()`, `projShutdown()`)
- Headers: `#ifndef _filename_h` / `#define _filename_h` guards
- Always pair init/shutdown; early `return FALSE` on errors

## Key Subsystems
| System | Files | Notes |
|--------|-------|-------|
| AI | `AI.cpp`, `CmdDroid.cpp`, `Group.cpp` | Droid orders, commander hierarchy |
| Pathfinding | `AStar.cpp`, `FPath.cpp`, `Gateway.cpp` | Gateway-based A* routing |
| Scripts | `LexYacc/`, `Script*.cpp` | Yacc/Lex compiled campaign scripts |
| Missions | `Mission.cpp`, `Levels.cpp` | Level loading, objectives |
| UI/HUD | `HCI.cpp`, `Display.cpp`, `Radar.cpp` | Widget-based interface |
| Multiplayer | `Multi*.cpp`, `Net*.cpp` | DirectPlay networking (deprecated API)
