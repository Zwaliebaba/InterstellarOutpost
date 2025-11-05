# InterstellarOutpost Copilot Brief

## Architecture & Flow
- Solution splits into `InterstellarOutpost/` (gameplay, UI, AI) and `Neuron/` (engine: rendering, audio, input, networking).
- Startup path: `WinMain.cpp` → `systemInitialize()` / `frontendInitialize()` → staged init in `Init.cpp` → per-frame loop in `Loop.cpp`.
- Game mode FSM (`GS_*` in `WinMain.h`) drives transitions between frontend menus, missions, and save/load screens.
- Shared object model via `BASE_OBJECT` (`Droid.h`, `Structure.h`, `Feature.h`); type logic depends on `objType` plus per-player lists.

## Graphics Modernization (Main Focus)
- Legacy renderer is DirectX 7: surface management in `Neuron/Screen.cpp`, draw calls in `Neuron/D3drender.cpp`, display entry in `Display3D.cpp`.
- Render state orchestration is in `Neuron/pieState.cpp`; texture atlas paging in `Neuron/pieTexture.cpp`; PIE mesh schema in `Neuron/imd.h` and `pieTypes.h`.
- Device/window management lives in `Neuron/Frame.cpp`; rework swap chain or device reset paths through `frameUpdate()` and `dispModeChange()`.
- Maintain PIE asset compatibility and fog/lighting toggles (`pie_SetFogStatus`, `ENGINE_D3D`) while porting toward DX9/DX12.

## Memory & Lifecycle Rules
- Use custom heaps: `memSetBlockHeap(psGameHeap|psMissionHeap|psMapHeap)` before `MALLOC`; avoid mixing with `new/delete`.
- Every init stage in `Init.cpp` has a matching shutdown; add cleanup alongside new allocations.
- Resources load through the WRF system (`resLoad`, `DisplayBuffer`); new assets should register there to keep pack files coherent.

## Build & Runtime Workflow
- Build command: `msbuild InterstellarOutpost.sln /p:Configuration=Debug /p:Platform=x86` (links against `Lib/QMixer.lib` and SDK libs under `DX9/`).
- Executable sets its working directory in `WinMain.cpp` via `FileSys::SetHomeDirectory`; keep relative asset paths intact.
- Logging and assertions rely on `DBPRINTF` and `ASSERT`; they integrate with the existing debug console.
- Timing/frame pacing handled by `Neuron/GTime.*`; suspend/resume hooks come from `FRAME_*` states returned by `frameUpdate()`.

## Gameplay & Systems Touchpoints
- AI stack spans `AI.cpp`, `CmdDroid.cpp`, `Group.cpp`; alliances persist in the `alliances` matrix.
- Mission and UI orchestration: campaign scripts (compiled via `LexYacc/`), mission flow in `Mission.cpp`, frontend screens in `Wrappers.cpp` and `FrontEnd.cpp`.
- HUD/radar rendering lives in `Display.cpp`, `MapDisplay.cpp`, and widget framework under `Neuron/Widget*.{h,cpp}`.

Be concise in changes, follow heap/teardown patterns, and document any rendering edits that affect the DX7→DX9/DX12 migration plan.
