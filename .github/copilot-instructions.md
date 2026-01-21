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

## Graphics System (DX7 → DX9 Migration)

### Migration Candidates (DX7-specific code to port)
| File | What to Change |
|------|----------------|
| `Neuron/D3drender.cpp` | Replace `LPDIRECT3DDEVICE3`, `LPDIRECT3DVIEWPORT3` with DX9 equivalents; update `BeginScene`/`EndScene`, `DrawPrimitive` calls |
| `Neuron/Screen.cpp` | Replace `LPDIRECTDRAW4`, `LPDIRECTDRAWSURFACE4` with DX9 device/swap chain; update surface creation and flip logic |
| `Neuron/Dx6TexMan.cpp` | Replace `LPDIRECT3DTEXTURE2` and `QueryInterface(IID_IDirect3DTexture2)` with `IDirect3DTexture9`; update `SetTexture()` calls |
| `Neuron/D3dmode.cpp` | Display mode enumeration – adapt to DX9 `EnumAdapterModes()` |

### Stable Abstraction Layer (preserve interfaces)
| File | Role |
|------|------|
| `Neuron/pieState.cpp/.h` | Render state abstraction (`pie_SetFogStatus`, `pie_SetDepthBufferStatus`, `pie_SetRendMode`) – keep API, update internals |
| `Neuron/Piedraw.cpp` | Shape rendering via `pie_Draw3DShape()` – uses `PIEVERTEX`/`D3DTLVERTEX`; adapt vertex format to DX9 FVF or vertex declarations |
| `Neuron/pieBlitFunc.cpp` | 2D blitting for UI/radar – calls low-level D3D; port but keep `pie_DrawImageFileID`, `pie_DrawRect` signatures |
| `Neuron/imd.h`, `Imdload.cpp` | PIE mesh loader – asset format unchanged, no migration needed |

### Key Types to Replace
```cpp
// DX7 → DX9 type mappings
LPDIRECTDRAW4         → IDirect3D9* (via Direct3DCreate9)
LPDIRECTDRAWSURFACE4  → IDirect3DSurface9* / swap chain
LPDIRECT3DDEVICE3     → IDirect3DDevice9*
LPDIRECT3DVIEWPORT3   → D3DVIEWPORT9 struct (no interface)
LPDIRECT3DTEXTURE2    → IDirect3DTexture9*
D3DTLVERTEX           → Custom vertex struct + FVF/vertex declaration
```

### Migration Strategy
1. Create DX9 device in `Screen.cpp` alongside existing DX7 code (feature flag)
2. Port `D3drender.cpp` render calls to DX9 behind abstraction
3. Update `Dx6TexMan.cpp` texture creation/binding
4. Remove DX7 code paths once DX9 is stable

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
