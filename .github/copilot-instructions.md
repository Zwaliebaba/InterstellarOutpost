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

## Asset Pipeline Quick Notes
- Textures authored as PCX and batch processed per `conv.cmd` (mirrors into both `Debug/Assets` and shipped assets).
- 3D models use PIE files in `Assets/Components`; loading implemented in `Neuron/ImdLoad.cpp`.
- Audio references resolved through `audio_id.h`; playback pipeline sits in `Neuron/Mixer.cpp` and requires QMixer runtime.

Be concise in changes, follow heap/teardown patterns, and document any rendering edits that affect the DX7→DX9/DX12 migration plan.

## Code Review Instructions

When reviewing code, focus on the following aspects:

- Adherence to coding standards defined in `.editorconfig`.
- Make coding recommendations based on the *C++ Core Guidelines*.
- Proper use of RAII and smart pointers.
- Correct error handling practices and C++ Exception safety.
- Clarity and maintainability of the code.
- Adequate comments where necessary.
- Compliance with the project's architecture and design patterns.
- Ensure that all public functions and classes are covered by unit tests located on tests\ where applicable. Report any gaps in test coverage.
- Check for performance implications, especially in geometry processing algorithms.
- Provide brutally honest feedback on code quality, design, and potential improvements as needed.
