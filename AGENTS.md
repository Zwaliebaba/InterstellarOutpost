# AGENTS.md

## Purpose
This repository contains a Windows/Visual Studio C++ game codebase split into a gameplay project and an engine project. Use this file as the quick operational guide for coding agents working in the repo.

## Repository layout
- `InterstellarOutpost/` — game code, frontend, gameplay systems, mission/campaign logic, and deployed assets
- `Neuron/` — engine/runtime code: rendering, input, audio, widgets, networking, loaders, utility code
- `.github/copilot-instructions.md` — repository-specific coding guidance

The solution contains two Visual C++ projects:
- `InterstellarOutpost/InterstellarOutpost.vcxproj`
- `Neuron/Neuron.vcxproj`

`InterstellarOutpost` references `Neuron`.

## Build environment
- Visual Studio / MSBuild only
- No CMake support
- Configurations: `Debug|Win32`, `Debug|x64`, `Release|Win32`, `Release|x64`
- Current toolset: `v145`
- Current language standard: `stdcpplatest`
- Both projects use precompiled headers via `pch.h` / `pch.cpp`
- Win32/x86 is still the primary validation target unless the task requires x64

Typical build command:

`msbuild InterstellarOutpost.sln /p:Configuration=Debug /p:Platform=x86`

## Startup flow
The main entry point is `InterstellarOutpost/WinMain.cpp`.
Typical flow is:
1. `WinMain()`
2. `frameInitialize()`
3. `systemInitialize()`
4. outer loop based on `gameStatus`
5. per-frame `frameUpdate()` / game loop processing

Important game states live in `WinMain.h`, including title/frontend and gameplay paths.

## Core architecture notes
### Ownership and objects
- Gameplay entities derive from `BASE_OBJECT`
- Per-player object collections use `ObjectList<T>` in `InterstellarOutpost/Base.h`
- `ObjectList<T>` owns objects with `std::list<std::unique_ptr<T>>`
- Iteration yields raw pointers
- `addFront()` / `addBack()` adopt ownership
- `detach()` returns a raw unowned pointer
- `extract()` returns `std::unique_ptr<T>`

Do not reintroduce deleted intrusive list patterns.

### Memory conventions
Prefer STL containers and standard ownership primitives.
Do not add new uses of legacy-style raw allocation patterns unless absolutely required by an existing subsystem.
Known legacy raw-allocation areas still exist in files such as `Map.cpp` and `Gateway.cpp`; treat them as legacy islands, not patterns to copy.

### Type conventions
Use standard C++ types directly:
- `bool`
- `uint32_t`, `int32_t`, `uint16_t`, `int16_t`, etc.

Avoid reintroducing removed aliases such as `UDWORD`, `SDWORD`, `BOOL`, `TRUE`, and `FALSE` except where Windows APIs require their own types.

For intentionally unused parameters, use `[[maybe_unused]]`.

## Rendering guidance
DX12 is the active renderer.

Current important layers/files:
- `Neuron/Renderer.*`
- `Neuron/Screen.*`
- `Neuron/GraphicsCore.*`
- `Neuron/DX12DrawLayer.*`

Important rules:
- Do not describe renderer work as mid-migration or transitional
- The DX9 → DX12 migration is not an active workstream; Phase 1 is complete
- The active renderer path is DX12
- The DX12 path is built on `GraphicsCore` and `DX12DrawLayer`, not on an `IRenderBackend` implementation
- Do not invent or maintain a parallel DX9 path unless a task explicitly requires historical investigation

## UI and frontend guidance
The widget/UI code frequently uses zero-initialized init structs, for example:
- `W_FORMINIT sFormInit = {};`

Frontend/title-screen behavior and gameplay behavior are often separated by `gameStatus`. Respect that split when changing code.

## Data and assets
A large amount of content is asset-driven. Common asset roots include:
- `InterstellarOutpost/Assets/WRF/`
- `InterstellarOutpost/Assets/Script/`
- `InterstellarOutpost/Assets/Stats/`
- `InterstellarOutpost/Assets/Messages/`
- `InterstellarOutpost/Assets/Audio/`
- `InterstellarOutpost/Assets/Texpages/`

Many of these areas are legacy and should not be broadly modernized during unrelated work.

## Editing rules for agents
- Make minimal, targeted changes
- Match the surrounding subsystem style
- Keep engine changes in `Neuron/` and gameplay changes in `InterstellarOutpost/` unless the task genuinely crosses that boundary
- Add matching cleanup for any new allocations, handles, or GPU resources
- Include `pch.h` first in new `.cpp` files unless there is a project-specific reason not to
- When adding files to a project, update both `.vcxproj` and `.vcxproj.filters` carefully
- Avoid duplicate MSBuild items
- Preserve XML validity in project files

## Validation guidance
After changes:
- Prefer building the affected configuration with MSBuild or Visual Studio
- Prefer Win32/x86 validation first
- If changing tests or testable code, run only the relevant tests first, then broader validation if needed
- For renderer changes, use the migration plan checkpoints and existing DX12 execution paths as the source of truth

## Areas that deserve extra caution
- Rendering migration code
- Legacy scripting/compiler-generated script sources
- Asset loading paths and deployment items in `.vcxproj`
- Networking compatibility code
- Object ownership transfer across `ObjectList<T>` boundaries

## Default agent behavior
If the task is unclear, inspect the solution structure first, then identify which project owns the behavior. Prefer authoritative project/source inspection over assumptions. Keep documentation and instructions in sync with the current codebase when you discover drift.
