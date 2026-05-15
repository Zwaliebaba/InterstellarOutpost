# 🎯 Remove PCX Texture Support and Simplify the DDS-Only Texture Pipeline

## Goal
Eliminate every PCX code path so that the codebase loads textures, image pages, and terrain tile sheets exclusively from DDS. Remove the `Neuron/Pcx.cpp` + `Neuron/pcx.h` module, drop the dual-source discriminators (`TEXPAGE_SOURCE`, `IMGPAGE_SOURCE`, `iV_TEX_TYPE_PCX`), retire the legacy 8-bit/`iSprite` texture-page APIs (`pie_AddBMPtoTexPages`, `pie_ReloadTexPage`, `iV_TexLoad`, `iV_TexLoadNew`, `pie_Download8bitTexturePage`, `pie_Reload8bitTexturePage`), and collapse the resource loaders to a single DDS path.

## Scope Decisions (confirmed)
1. Terrain tile sheet (`HWTERTILES`) now has a DDS replacement — replace `tilesPCX`/`makeTileTexturePages`/`remakeTileTexturePages` with a direct DDS texture page registration.
2. Legacy 8-bit/`iSprite` texture APIs are deleted (not stubbed).
3. `TEXPAGE_SOURCE` / `IMGPAGE_SOURCE` enums and the `iSprite*` / `tex.bmp` fields are removed; everything is treated as DDS.
4. `Neuron/Pcx.cpp` and `Neuron/pcx.h` deleted from disk and from `Neuron.vcxproj` (+ filters).
5. Confirmed no non-texture PCX consumers exist.

## Surface Area to Touch
- **Delete:** `Neuron/Pcx.cpp`, `Neuron/pcx.h`.
- **Project files:** `Neuron/Neuron.vcxproj`, `Neuron/Neuron.vcxproj.filters` — remove `ClCompile`/`ClInclude` entries for `Pcx.cpp`/`pcx.h`. Verify via `Select-String` first per instruction file rule.
- **Includes to drop:** `#include "pcx.h"` in `InterstellarOutpost/Data.cpp` and `Neuron/Tex.cpp`.
- **`Neuron/tex.h`:**
  - Remove `iV_TEX_TYPE_PCX`, keep only `iV_TEX_TYPE_DDS` (or remove the type param entirely — see step 6).
  - Remove `enum TEXPAGE_SOURCE` and the `source` field from `iTexPage`.
  - Remove `tex.bmp` / `xshift` use as PCX bookkeeping; `iTexPage` keeps `pNativeTexture`, width, height, name, `bResource`. Drop `textPage3dfx` (dead — only PCX paths set it).
  - Remove prototypes: `pie_AddBMPtoTexPages`, `pie_ReloadTexPage`, `iV_TexLoad`, `iV_TexLoadNew`. Keep `pie_AddNativeTextureToTexPages`, `pie_TexInit`, `pie_TexShutDown`, `iV_IsPower2`, `FindTextureNumber`.
- **`Neuron/Tex.cpp`:**
  - Delete `pie_AddBMPtoTexPages`, `iV_TexLoad`, `iV_TexLoadNew`, `pie_ReloadTexPage` and the PCX branch in `texInitPage` (default-init via DDS source only).
  - Update `pie_TexShutDown` to skip the `iV_HeapFree` of `tex.bmp` (no longer present); only clear `pNativeTexture` pointers (D3D9 release is owned by the resource handler / `TEXTUREPAGE`).
  - Update `pie_TexInit` to zero the simplified `iTexPage` fields.
- **`Neuron/PieTexture.cpp` + `Neuron/pieTexture.h`:** delete `pie_Download8bitTexturePage` and `pie_Reload8bitTexturePage`. Keep `pie_GetLastPageDownloaded` (still used by tile code, but tile code is going away — remove it too if no remaining callers after the terrain refactor).
- **`Neuron/ImgPageDef.h`:** drop the `IMGPAGE_SOURCE` enum and the `pSprite` field. `IMGPAGE_DATA` becomes `{ IDirect3DTexture9* pTexture; UDWORD width; UDWORD height; }`.
- **`Neuron/BitImage.cpp` (`LoadTextureFile`):** remove the PCX branch; always register the DDS texture via `pie_AddNativeTextureToTexPages`. The `iSprite* pSprite` out-parameter becomes a thin shim (width/height only) or can have its `bmp` field permanently `nullptr` — verify callers still only read width/height.
- **`InterstellarOutpost/Data.cpp`:**
  - Remove `#include "pcx.h"` and the helper `dataIsDDS` (no longer needed as a discriminator) — or keep it only as a sanity-check assertion that every loaded blob *is* DDS, then `Fatal` otherwise.
  - `dataIMGPAGELoad` / `dataIMGPAGERelease`: drop the PCX branch entirely; assume DDS.
  - `bufferTexPageLoad`: collapse to the DDS-only path. The "already loaded" branch always calls `dataReloadDDSTexturePage`. Rename helpers (`dataCreateDDSTexturePage` → `dataCreateTexturePage`, `dataReloadDDSTexturePage` → `dataReloadTexturePage`) since DDS is the only format.
  - `dataHWTERTILESLoad` / `dataHWTERTILESRelease`: rewrite to load a single DDS terrain atlas via `DirectX::CreateDDSTextureFromMemory`, register it through `pie_AddNativeTextureToTexPages`, and populate `tileTexInfo[]` from a fixed atlas layout (the existing 256×256 page layout). Remove `tilesPCX`, `bTilesPCXLoaded`, `tilesRAW`, `numPCXTiles`, `pcxBufferTo16Bit`, `getRectFromPage`, `putRectIntoPage`, `makeTileTextures`, `remakeTileTextures`, `makeTileTexturePages`, `remakeTileTexturePages` from `InterstellarOutpost/Texture.cpp` and `Texture.h`. Keep `buildTileIndexes`, `getTileXIndex`, `getTileYIndex`, `getTileRadarColours`, `freeTileTextures`, and `tileTexInfo`.
- **`InterstellarOutpost/Texture.cpp` / `Texture.h`:** strip the PCX-tile machinery (above) and remove `extern iSprite tilesPCX;`. `getTileRadarColours` will need to derive radar colours from the DDS texel data; simplest path is to keep a lock-and-read step (the existing `Bitmap` class in `TextureManager.cpp` already shows how to read raw DDS bits) or precompute colours offline — flag for executing agent that this may require a small helper that locks the DDS top mip and samples per tile.
- **`Neuron/Texd3d.h` / `Texd3d.cpp`:** delete the PCX-only fields/paths in `TEXPAGE_D3D` (palette pointer, etc.) and any `dtm_LoadTexSurface` callers that operate on `iSprite` data. Inspect `dtm_LoadTexSurface` — if only the deleted PCX loaders called it, remove it; otherwise leave it.
- **`InterstellarOutpost/Texture.h` `TEXTUREPAGE` struct:** drop `Texture` (iSprite) and `Palette` fields; keep only `NativeTexture`.

## Risks / Things to Verify Before Editing
- `getTileRadarColours()` currently samples `tilesPCX.bmp` directly; after migration it must sample the DDS atlas. Plan to implement by either (a) decoding the DDS into a temporary `std::vector<uint8_t>` once at load time via `LoaderHelpers::LoadTextureDataFromMemory` (already used by `TextureManager`), then computing radar colours from that buffer, or (b) shipping a side-by-side radar-colour table in the asset. The executing agent should pick (a) for minimal asset-pipeline impact.
- `pie_GetLastPageDownloaded()` returns `_TEX_INDEX`. Confirm no remaining caller after tile-page code is removed; otherwise leave it.
- `Display3d.cpp` and `Droid.cpp` references in the search results — confirm none of them call the removed APIs (visual scan during execution); the prior search shows hits but they appear to be unrelated identifier matches.
- `Texd3d.cpp::dtm_LoadTexSurface` is the legacy PCX upload path — verify it is no longer referenced after this pass; if not, delete it.
- Project file edits: use `Select-String` to confirm `Pcx.cpp`/`pcx.h` lines exist before removing; preserve XML structure (per `copilot-instructions.md`).
- Build must remain x86 Debug; run `msbuild InterstellarOutpost.sln /p:Configuration=Debug /p:Platform=x86` after each major step.

**Progress**: 0% [░░░░░░░░░░]

**Last Updated**: 2026-05-15 07:57:27

## 📝 Plan Steps
- 🔄 **Audit references — run `Select-String -Path .\InterstellarOutpost\*,\.\Neuron\* -Pattern 'pcx|PCX|iV_PCX|pie_PCX|TEXPAGE_SOURCE|IMGPAGE_SOURCE|iV_TEX_TYPE_PCX|tilesPCX|tilesRAW|makeTileTexturePages|remakeTileTexturePages|pie_AddBMPtoTexPages|pie_ReloadTexPage|iV_TexLoad|pie_Download8bitTexturePage|pie_Reload8bitTexturePage' -SimpleMatch` and confirm the touch list matches the surface area above.**
-  **Simplify `Neuron/ImgPageDef.h` — collapse `IMGPAGE_DATA` to DDS-only fields and remove `IMGPAGE_SOURCE`.**
-  **Simplify `Neuron/tex.h` — remove PCX type constant, `TEXPAGE_SOURCE`, PCX-only `iTexPage` members, and the obsolete prototypes; keep only the DDS-oriented API.**
-  **Rewrite `Neuron/Tex.cpp` — delete `pie_AddBMPtoTexPages`, `iV_TexLoad`, `iV_TexLoadNew`, `pie_ReloadTexPage`, prune `texInitPage`, fix `pie_TexInit`/`pie_TexShutDown` for the slimmed-down `iTexPage`, and drop the `#include "pcx.h"`.**
-  **Simplify `Neuron/PieTexture.cpp` / `pieTexture.h` — remove the 8-bit upload/reload functions; remove `pie_GetLastPageDownloaded` if no callers remain.**
-  **Update `Neuron/BitImage.cpp::LoadTextureFile` — DDS-only path, always call `pie_AddNativeTextureToTexPages`, write width/height into `iSprite` out param.**
-  **Trim `Neuron/Texd3d.h` / `Texd3d.cpp` — remove PCX-only fields (`psPalette`, etc.) and the now-unused `dtm_LoadTexSurface` if confirmed orphaned.**
-  **Refactor `InterstellarOutpost/Data.cpp` — drop `#include "pcx.h"`, drop `dataIsDDS` branching, collapse `dataIMGPAGELoad`/`dataIMGPAGERelease`/`bufferTexPageLoad`/`dataReloadDDSTexturePage` to a single DDS path, and rewrite `dataHWTERTILESLoad`/`dataHWTERTILESRelease` to load a single DDS atlas.**
-  **Refactor `InterstellarOutpost/Texture.cpp` and `Texture.h` — remove `tilesPCX`, `tilesRAW`, `numPCXTiles`, `pcxBufferTo16Bit`, `getRectFromPage`, `putRectIntoPage`, `makeTileTextures`, `remakeTileTextures`, `makeTileTexturePages`, `remakeTileTexturePages`; reimplement `getTileRadarColours` using `LoaderHelpers::LoadTextureDataFromMemory` on the DDS atlas buffer; simplify `TEXTUREPAGE` to `{ IDirect3DTexture9* NativeTexture; }`.**
-  **Delete files — remove `Neuron/Pcx.cpp` and `Neuron/pcx.h` from disk.**
-  **Update project files — remove the corresponding `ClCompile`/`ClInclude` entries from `Neuron/Neuron.vcxproj` and `Neuron/Neuron.vcxproj.filters` after verifying the entries exist; keep the rest of the XML structure intact.**
-  **Build & smoke test — `msbuild InterstellarOutpost.sln /p:Configuration=Debug /p:Platform=x86`; resolve any leftover references the audit missed; run the title screen + a mission load to confirm terrain tiles, IMGPAGE atlases, and standalone TEXPAGEs render correctly.**
-  **Final sweep — re-run the `Select-String` audit from step 1 to confirm zero matches for PCX-related identifiers (other than any intentional comments noting the removal).**

