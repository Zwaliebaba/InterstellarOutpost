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
All entities inherit `BASE_OBJECT` via macros in `Base.h`:
```cpp
// Types: OBJ_DROID, OBJ_STRUCTURE, OBJ_FEATURE, OBJ_BULLET, OBJ_TARGET
// Per-player linked lists in ObjMem.h:
for (DROID* psCurr = apsDroidLists[player]; psCurr; psCurr = psCurr->psNext) { ... }
for (STRUCTURE* psStruct = apsStructLists[player]; psStruct; psStruct = psStruct->psNext) { ... }
```

## Memory Management
**Legacy code** uses block heap – being migrated to modern C++:
```cpp
// LEGACY (existing code):
memSetBlockHeap(psGameHeap);
void* p = MALLOC(size);
FREE(p);
memSetBlockHeap(nullptr);

// NEW CODE: prefer std::unique_ptr, std::vector, std::make_unique
```

## Types & Conventions
Legacy types in `Neuron/types.h` – **new code can use modern C++ types**:
| Legacy | Modern (preferred for new code) |
|--------|--------------------------------|
| `BOOL`, `TRUE`, `FALSE` | `bool`, `true`, `false` |
| `UDWORD`, `SDWORD` | `uint32_t`, `int32_t` |
| `UWORD`, `SWORD` | `uint16_t`, `int16_t` |

Naming: `moduleAction()` – e.g., `droidUpdate()`, `structureShutdown()`, `fpathInitialize()`
Headers: Use `#pragma once`

## Rendering
**Current:** DX9 via `Renderer.h` facade
**Migration target:** DX12 using `GraphicsCore.h` (`Neuron::Graphics::Core`)

```cpp
// Current DX9 API:
#include "Renderer.h"
Renderer::BeginFrame();
Renderer::DrawLine(0, 0, 100, 100, COL_WHITE);
Renderer::EndFrame();
Renderer::Present(ClearMode::Black);

// Future DX12 API (GraphicsCore.h):
Neuron::Graphics::Core::Startup();
Neuron::Graphics::Core::Prepare();
// ... render commands via command list ...
Neuron::Graphics::Core::Present();
```

## Widget System (UI)
Init struct pattern – replace `memset` with {} before use:
```cpp
W_FORMINIT sFormInit = {};  // Zero-initialize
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
**Currently x86** – legacy codebase, but no technical x86-only dependencies remain (DirectSound + Windows Multimedia API both support x64).
- When editing project files (e.g., .vcxproj):
  - Preserve valid XML structure; avoid introducing stray text nodes or invalid XML.
  - Before adding any ClCompile or ClInclude entry, check whether that entry already exists in the file (e.g., using Select-String or grep) to avoid duplicate project item errors in Visual Studio.

## Debugging
```cpp
DebugTrace("Message: {}", value);  // Debug trace (double parens required)
Fatal("Fatal error message");  // Fatal in debug builds
DEBUG_ASSERT(condition, "message");      // Debug assertion
```

## Subsystems & Migration Status
| Area | Key Files | Status |
|------|-----------|--------|
| AI/Orders | `AI.cpp`, `Order.cpp`, `CmdDroid.cpp` | Stable |
| Pathfinding | `AStar.cpp`, `FPath.cpp`, `Gateway.cpp` | Stable |
| Scripting | `LexYacc/*.y`, `Script*.cpp` | **Legacy** – will be replaced |
| Rendering | `Renderer.h`, `DX9Backend.*` | **Migrating** to DX12 via `GraphicsCore.h` |
| Networking | `Multi*.cpp`, `Net*.cpp` | **Replacing** DirectPlay with WinSock2 UDP |
| Memory | `Mem.h`, `Block.h`, `Heap.h` | **Migrating** to modern C++ |

## Migration Guidelines
When writing **new code**, prefer:
- Modern C++ (`std::unique_ptr`, `std::vector`, `uint32_t`, `bool`)
- `#pragma once` for headers
- `GraphicsCore.h` patterns for new rendering code
- WinSock2 for new networking code
- `winrt::com_ptr<T>` for COM objects and `winrt::check_hresult()` for HRESULT error handling

When modifying **existing code**, match surrounding style until migration.
