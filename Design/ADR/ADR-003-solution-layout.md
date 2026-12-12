# ADR-003 — Solution layout: two libraries, an executable and two test suites

**Status:** accepted, 2026-12-12. The project table, edges, filters and header registry are **superseded by ADR-004**; the solution file, the build settings and the sprite bake stand. The open point below was closed by `Build/CheckProjectFiles.py`.

## Context

AGENTS.md §2 leaves the concrete layout to be settled when the first project is created, and recorded there and in an ADR. The constraints it sets are flat project folders, edges that run one way with the engine never knowing the game (R9), functional filters, no CMake and no package manager, and builds through the solution. `Design/MVP-Flight.md` §8 proposed four projects with **Game as the executable**. That shape has one flaw: a test project cannot link an executable, so every game rule the MVP tests — flight, blocking, engine animation, the station field, the camera — would have to move into the engine, where it does not belong, or go untested.

## Decision

`InterstellarOutpost.slnx` at the root, the Visual Studio 2026 XML solution: x64 only, Debug and Release. Five projects, each a standard Visual Studio 2026 `.vcxproj` with its `.filters`:

| Project | Type | Namespace | Holds |
|---|---|---|---|
| `Engine` | static library | `Engine` | Window, device, swap chain, renderer, shaders, DDS and sidecar readers, animation timing, projection, directions, draw order, keyboard state |
| `Game` | static library | `Game` | Flight tuning, input mapping, ship flight and blocking, engine animation, station field, camera, starfield, the flight scene |
| `InterstellarOutpost` | Windows application | — | `Main.cpp`: entry point, fixed 60 Hz loop, error reporting |
| `EngineTests` | native unit test DLL | `EngineTests` | Tests of `Engine` |
| `GameTests` | native unit test DLL | `GameTests` | Tests of `Game` |

- **Game is a library, and the executable is a third project.** This is the deviation from MVP-Flight.md §8, made for the reason above; the executable is one file.
- **Edges:** `Game` → `Engine`; `InterstellarOutpost` → `Engine`, `Game`; `EngineTests` → `Engine`; `GameTests` → `Engine`, `Game`. Each is a `ProjectReference`, and each consumer names the other projects' folders as `$(SolutionDir)<Project>` include directories; no project lists its own.
- **Linking Direct3D:** `d3d12.lib`, `dxgi.lib` and `dxguid.lib` are listed by the executable and by `EngineTests`, whose renderer test pulls the renderer's object file in. The libraries link nothing.
- **Every project states**, identically in Debug and Release: toolset `v145`, `WindowsTargetPlatformVersion` 10.0, `stdcpplatest`, `/permissive-`, `/W4 /WX`, `/fp:precise`, `/arch:AVX2`, `/sdl`, `/MP`, Unicode, and the precompiled header `pch.h` (created by `pch.cpp`). The configurations differ only in what AGENTS.md §3 allows: `UseDebugLibraries`, `_DEBUG`/`NDEBUG`, `FunctionLevelLinking`/`IntrinsicFunctions`, `WholeProgramOptimization`, `LinkIncremental`, `EnableCOMDATFolding` and `OptimizeReferences`.
- **The sprite bake is a pre-build event of the executable:** `python "$(SolutionDir)Tools\BakeSprites.py" --out "$(SolutionDir)x64\Sprites"`. The game loads `..\Sprites\` relative to itself, which is `x64\Sprites` for either configuration. Measured: the bake writes all 63 sprites in 0.5 s (its own timing line, on the development container). This closes the point ADR-001 left open, and makes Python 3.12+ a build requirement, which R14 allows for tools.
- **Engine's pre-build event creates `Engine\CompiledShader`**, because the shader compiler writes its headers there and does not create the folder.
- **Tests** use the Microsoft C++ Unit Test Framework from `$(VCInstallDir)Auxiliary\VS\UnitTest`, run by `vstest.console.exe`. Each suite has real tests from its first commit, so neither carries the `SuiteSmoke` placeholder AGENTS.md §3 describes.
- **Filters are functional:** `Build` (the precompiled header), `Platform`, `Input`, `Rendering`, `Sprites`, `Math` and `Shader` in Engine; `Flight`, `World` and `Presentation` in Game; `Application` in the executable; the test suites mirror the area under test.
- **`.clang-tidy`'s header registry** names `Engine`, `Game` and `InterstellarOutpost`.

## What this forecloses

- **Game logic in the executable.** Anything that wants a test lives in `Game`; `Main.cpp` stays the seam with Windows.
- **Engine code that names a game concept.** `Engine` cannot include a `Game` header: the include path does not reach it.
- **A second platform or a CMake build.** Neither project file nor solution has a place for one.

## Left open

- **`Build/CheckProjectFiles.py`**, which would check this layout, the filters and the Debug/Release alignment mechanically. It does not exist yet (AGENTS.md §6); the alignment was produced by generating both configurations from one list and checked by reading.
