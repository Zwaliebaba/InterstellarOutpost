# dx12-migration.md — Renderer migration: DX9 → DirectX 12 (GraphicsCore)

Plan for replacing the legacy DirectX 9 renderer with a DirectX 12 renderer
built on `Neuron::Graphics::Core`. This is the authoritative plan for the
rendering work; `copilot-instructions.md` links here.

**Status:** Phases 1–4 complete. The migration is done — DX12 is the only
renderer and the entire DX9 stack has been deleted. Phase 3e (fog / GPU
lighting parity) was dropped by project decision. Open questions O1–O5
resolved (see §4).

---

## 1. Where we are today

Three things draw, and they do not share a path:

1. **`Renderer` facade** (`Renderer.h/.cpp`) — the 2D/UI API
   (`Renderer::DrawLine`, blit, text, …). ~183 call sites in `InterstellarOutpost/`.
   Routes to an `IRenderBackend`.
2. **`IRenderBackend` / `DX9Backend`** — `DX9Backend` is the **only**
   implementation (the `DX12Backend` stub and its factories were deleted).
3. **`pie_*` + `D3drender.cpp`** — the 3D world renderer (terrain, IMD models,
   effects). It fetches `IDirect3DDevice9*` **directly** and bypasses
   `IRenderBackend` entirely.

The DX9 renderer is **pure fixed-function**: ~46 `SetRenderState`, ~12
`SetTextureStageState`, `DrawPrimitiveUP`/`DrawIndexedPrimitiveUP` immediate
draws, `D3DFVF_*` vertex formats. There are **no shaders**.

`Neuron::Graphics::Core` (`GraphicsCore.h`) already exists and is a competent
DX12 **device/swapchain/command-list/fence** layer: `Startup`,
`SetWindow(HWND)` (HWND swapchain via `CreateSwapChainForHwnd`), `Prepare`,
`Present`, `GetCommandList()` (`ID3D12GraphicsCommandList7`),
`ExecuteCommandList`, `AllocateDescriptor`, RTV/DSV access. It requires feature
level **12.0**. Supporting building blocks are present: `RootSignature`,
`PipelineState`, `DescriptorHeap`, `GpuBuffer`, `FrameResource`,
`SamplerManager`, `ResourceStateTracker`, `d3dx12.h`, `LoaderHelpers.h`.

What is **missing**: nothing instantiates `Core`; there is no draw layer on top
of it (PSOs, root signature, shaders, dynamic vertex buffers, a DX12 texture
loader); and `NeuronClient`/`ClientEngine`/`GameMain` (a UWP-style app shell
that also references `Core`) is dead code not wired to the Win32 entry point.

### Decisions taken

- The DX12 renderer is built on **GraphicsCore**, not as an `IRenderBackend`.
- DX12 is the target (not DX11).
- `IRenderBackend` / `DX9Backend` / `D3drender.cpp` / the `Renderer` facade are
  all retired once DX12 reaches parity.
- A future move to a WinRT/UWP app model is planned; `GameMain`/`ClientEngine`
  are kept for that but the migration below drives `Core` directly from the
  existing Win32 loop (see Open Question O3).

### Hard constraint — build verification

Changes here **cannot be build-verified in the Linux/cloud session** — there is
no `CMakeLists.txt` and the projects are MSBuild + DirectX only. Every phase
must be compiled (x86 Debug **and** Release) and run on Windows before the next
phase starts. Each phase below lists explicit run checkpoints.

---

## 2. Strategy

**Keep the public APIs stable; swap the implementation underneath.**

Game code calls `Renderer::*` and `pie_*`. If those signatures are preserved,
the ~183 facade call sites and all gameplay code stay untouched. The migration
replaces what is *below* those APIs.

**Run DX9 and DX12 side by side behind a switch** until DX12 is at parity. A
runtime flag (e.g. `--renderer=dx12`, default `dx9`) selects which renderer
`Screen.cpp` brings up. DX9 stays shippable the whole way; DX12 is never a
broken default. The two never share the HWND swapchain at runtime — only one
renderer is initialised per launch.

**Build a small mid-level draw layer** on GraphicsCore — call it the *DX12
draw layer* — that the `Renderer` facade and the `pie_*` layer record into. It
owns: the root signature, the PSO cache, the shader set, per-frame dynamic
vertex/index buffers, and the texture/SRV manager. GraphicsCore stays the
device/swapchain layer; the draw layer is the new code.

---

## 3. Phases

Phases are sequential. Each ends at a buildable, runnable checkpoint.

### Phase 0 — Bring up GraphicsCore — **implemented**

**Goal:** prove the DX12 device, swap chain and present loop work.

**Implemented as a self-contained validation harness** rather than by threading
branches through the DX9-entangled game loop. The earlier draft proposed a
`RendererKind` switch inside `Screen.cpp`; that would have required guarding
dozens of DX9 entry points so `--renderer=dx12` could "boot without crashing"
for a mode that cannot render the game anyway. The harness reaches the same
goal — validate device/swapchain/present — with **zero changes to the working
DX9 renderer**. The real game-window/frame-loop integration happens in Phase 2,
once there is actually something to draw.

- New files `Neuron/DX12Renderer.{h,cpp}`: `DX12Renderer::RunValidation()`
  registers a standalone Win32 window, calls `Core::Startup()` +
  `Core::SetWindow()`, and runs a `PeekMessage` loop that each idle iteration
  records `Core::Prepare()` → `ClearRenderTargetView`/`ClearDepthStencilView` →
  transition to `PRESENT` → `Core::Present()`. The clear colour cycles so it is
  visually obvious frames are presenting. `WM_SIZE` → `Core::WindowSizeChanged`;
  device-lost is handled inside `Core::Present`.
- `WinMain.cpp`: if the command line contains `--renderer=dx12`, dispatch to
  `DX12Renderer::RunValidation()` and return — the DX9 game path is not entered.
- `DX12Renderer.cpp` carries `#pragma comment(lib, ...)` for `d3d12.lib`,
  `dxgi.lib`, `dxguid.lib` (the project did not previously link them, since
  nothing referenced GraphicsCore's symbols).

**Touches:** new `Neuron/DX12Renderer.{h,cpp}`; `WinMain.cpp` (one dispatch);
`Neuron.vcxproj` / `.filters`. The DX9 renderer is untouched.
**Checkpoint (needs Windows):** build x86 Debug + Release; launch with
`--renderer=dx12` → a window shows a cycling clear colour, resizes cleanly,
closes on Esc/close; launch without the switch → game runs on DX9 unchanged.
**Risk:** low — additive, isolated in new files.

### Phase 1 — DX12 draw-layer infrastructure — in progress

**Goal:** the pieces every draw needs, with nothing drawing yet.

**Phase 1a — shader build pipeline + UI shaders — done.** `Neuron/Shaders/`
holds the HLSL sources; `Neuron.vcxproj` compiles each `.hlsl` as an
`FxCompile` item (shader model 5.1) to a byte-array header in
`Neuron/CompiledShaders/` (`g_<name>`), which the renderer will `#include`.
The generated headers are git-ignored build output; `CompiledShaders/.gitkeep`
keeps the directory present for the compiler. The first shaders are
`UI_VS.hlsl` / `UI_PS.hlsl` — the 2D path: pre-transformed screen-space verts
to clip space, vertex colour modulated by a texture (untextured draws bind a
1×1 white texture). Their register layout (`b0` projection CBV, `t0` texture,
`s0` sampler) is the contract the Phase 1b root signature must match.

**Phase 1b — UI draw pipeline + textured-quad checkpoint — done.**
`Neuron/DX12DrawLayer.{h,cpp}` builds, on `Core`, the UI root signature
(`b0` CBV, `t0` SRV table, `s0` static sampler), the UI `GraphicsPSO` (the
compiled `UI_VS`/`UI_PS`, the `TransformedVertex` input layout, alpha blend,
no depth, no cull), a constant buffer, a vertex buffer and a procedural
checkerboard texture (created + uploaded via `Core`'s command list).
`DrawTexturedQuad()` records the quad; the validation harness
(`DX12Renderer.cpp`) calls it each frame after the clear. The vertex shader's
pixel→clip transform is a scale+bias (no matrix), avoiding HLSL packing
ambiguity.

**Phase 1c — dynamic geometry + PSO cache — done.** `DX12DrawLayer` submits
arbitrary quads via a per-frame dynamic (ring) vertex buffer instead of a
static one, and holds one pipeline state per blend mode (opaque / alpha /
additive) selected per draw. The root signature and pipeline states are now
heap-owned and released in `Shutdown()` before `Core::Shutdown()` — fixing a
`LIVE ID3D12RootSignature` / `ID3D12PipelineState` leak the debug layer
reported (file-scope objects were destroyed only at process exit, after the
live-object report). The validation harness draws three quads in two blend
modes.

**Phase 1d — asset pipeline — done.** `DX12DrawLayer` has a texture registry:
index 0 is the procedural checkerboard; `LoadTexture(path)` loads a
legacy-header DDS file (BC-compressed or uncompressed, with mip chain) — DDS
parsing via `DirectX::LoaderHelpers`, GPU upload via `d3dx12`'s
`UpdateSubresources` — caches it by path and returns an index. `DrawQuad`
takes a texture index. The validation harness loads an optional
`validation.dds` from the working directory. DX10-extended-header DDS is not
yet supported (a follow-up if game assets need it).

1. **Texture loader.** Port `DDSTextureLoader` to DX12 (DirectXTK
   `DDSTextureLoader12` is the reference; `LoaderHelpers.h` already in the tree
   may cover most of it). Upload via the command list + an upload heap.
2. **Texture/SRV manager.** Wraps loaded textures, owns an SRV descriptor heap,
   hands out `D3D12_GPU_DESCRIPTOR_HANDLE`s. (`DescriptorHeap`/`SamplerManager`
   are the building blocks.)
3. **Root signature.** One root signature covering: a transform/constants CBV,
   one texture SRV table, one sampler. (`RootSignature.*`.)
4. **Shader set (HLSL).** Replaces the fixed-function pipeline:
   - `ui` — pre-transformed, pre-lit, textured/untextured + alpha
     (`TransformedVertex`).
   - `world` — untransformed, vertex-lit, fogged, textured (`Vertex3D` /
     `PIEVERTEX`); world/view/projection from `Transform`.
   Fixed-function fog and vertex lighting move into these shaders.
   Sources live in `Neuron/Shaders/` and are compiled offline to byte-array
   headers in `Neuron/CompiledShaders/` via an MSBuild step (decision O2) —
   set this build step up first, with the first shader, so the rest of
   Phase 1 can `#include` compiled shaders directly.
5. **PSO cache.** Map a render-state key (blend mode, depth test/write, cull,
   topology, shader) → cached `ID3D12PipelineState`. Each distinct DX9
   `SetRenderState`/`SetTextureStageState` combination becomes one PSO key.
   (`PipelineState.*`.)
6. **Per-frame dynamic geometry.** Ring-buffered upload vertex/index buffers
   (`GpuBuffer`/`FrameResource`) to replace `DrawPrimitiveUP`.

**Touches:** new files under the `Graphics\Backends\DX12` filter; new `.hlsl`
shaders + a build step to compile them (DXC, offline or at load).
**Checkpoint:** unit/eyeball harness — load one DDS texture and draw one
textured quad through the new layer in `--renderer=dx12`.
**Risk:** medium. **Investigate first:** is `LoaderHelpers.h` already a DX12
DDS loader? Confirm `FrameResource.h` being `#include`d by `Resource_y.cpp` is
an unrelated name collision, not a real dependency.

### Phase 2 — 2D / UI path (the `Renderer` facade)

**Goal:** title screen, menus and HUD render under DX12.

Split into three sub-steps by blast radius:

**Phase 2a — 2D primitives — done.** `DX12DrawLayer` gained the primitive set
the `Renderer` facade's 2D section decomposes into: `DrawLine` (a rotated thin
quad) and `DrawRectOutline` (four edge quads), alongside the existing
`DrawQuad`. A shared `SubmitQuad` helper records each. All additive — no
existing file outside the DX12 path is touched; the harness demonstrates them.

**Phase 2b — facade routing — done.** `Renderer.cpp` gained a `RenderMode`
(`DX9` default / `DX12`, set via `Renderer::SetRenderMode`). Each routed
function early-returns into `DX12DrawLayer` when the mode is `DX12`, leaving
the DX9 / PIE path completely untouched below the guard. Routed: `BeginFrame`
and the colour 2D primitives (`DrawLine`, `DrawBox`, `DrawFilledBox`,
`DrawFilledBoxIndex`, `DrawTransBox`, `DrawTransBoxColored`); `Initialize`,
`Shutdown`, `EndFrame` and `Present` are made DX12-safe (no-op / record-dims).
Facade signatures are unchanged, so the ~183 game call sites do not change.
The validation harness now drives these facade ops to verify the routing.
Still to route: `DrawImage`/`DrawImageTile` — they need the `IMAGEFILE` → DX12
texture path, folded into Phase 2c.

**Phase 2c-1 — `Screen.cpp` display path — done.** `Screen.cpp` gained
guarded DX12 branches: when the renderer mode is `DX12`, `screenInitialize`
brings up `Core` + `DX12DrawLayer` (instead of the DX9 device) and opens the
first frame; `screenFlip` presents through `Core` and opens the next;
`screenShutDown`/`screenClear`/`screenTestCooperativeLevel`/`screenToggleMode`
are made DX12-safe. A static `PrepareDX12Frame` helper does the per-frame
`Core::Prepare` + clear. Every branch is guarded, so the DX9 game (which never
sets DX12 mode) is untouched. The validation harness now drives this exact
path — `screenInitialize` / `screenFlip` / `screenShutDown` — instead of
calling `Core` directly, so the game's display path is verified.

**Phase 2c-2 — run the game's UI under DX12 — in progress.** The menus,
widgets and text do **not** call the `Renderer` facade — they call `pie_*`
directly (widgets → `pie_BoxFillIndex`/`pie_Line`; text → `pie_DrawImage`; the
`iV_*` macros in `rendmode.h` alias to `pie_*`). Rather than add DX12 branches
*inside* `pie_*` (which deepens reliance on PIE), the UI is moved *onto* the
`Renderer` facade, which is already DX9/DX12-routed. Sub-steps:

- **2c-2 step 1 — image primitive — done.** `DX12DrawLayer::DrawTexturedQuad`
  draws a UV sub-rectangle of a texture — the foundation for images and text
  glyphs.
- **2c-2 step 2 — texture pages + `Renderer::DrawImage` — done.**
  `DX12DrawLayer` gained `LoadTextureFromMemory`, a texture-page table
  (`SetTexturePage`) and `DrawImageRegion` (texel rect → normalised UVs →
  `DrawTexturedQuad`). `Renderer::DrawImage`/`DrawImageTile` got a DX12 branch
  that resolves the `IMAGEDEF`. `Data.cpp`'s texture-page loader
  (`dataCreateTexturePage`/`dataReloadTexturePage`) got a guarded DX12 branch:
  it loads the DDS page into the DX12 draw layer instead of creating a DX9
  texture. The facade's DX9 branch is unchanged (`pie_*`) — DX12-path-only,
  per decision. Not harness-verifiable (texture pages need the game's asset
  loader); exercised once the game runs under DX12 (step 5).
- **2c-2 step 3 — text renderer — done.** `pie_TextRender` /
  `pie_TextRender270` got a DX12 branch that draws each glyph (a sub-image of
  the font's texture page) through `Renderer::DrawImage`, modulated by the
  current text colour. `Renderer::DrawImage` gained an ARGB `color` parameter
  for this. (270-rotated text is drawn upright for now. Open item: glyph and
  image atlases may rely on black colour-keying for transparency — if so the
  DX12 image path needs a black-discard; assess once the game renders.)
- **2c-2 step 4 — migrate callers off `pie_*` — done.** The facade's DX9 2D
  path now delegates uniformly to `pie_*` (the `DrawPrimitivesImmediate`
  sub-path is dropped), so moving callers onto the facade is DX9-neutral and
  the DX12 path is unaffected. The `iV_*` macros in `rendmode.h` are
  repointed from `pie_*` to `Renderer::*`, and the ~46 direct
  `pie_Line`/`pie_Box`/`pie_BoxFill*`/`pie_*TransBoxFill` call sites across the
  widget files (`Bar`/`Button`/`EditBox`/`Form`/`Slider`/`Tip`), `Piefunc`,
  and `Display3d`/`MultiInt`/`Scores` are migrated to `Renderer::*`. The
  `pie_*` 2D colour primitives remain only as the facade's DX9 backend.
- **2c-2 step 5 — `pie_*` 3D inert + `WinMain` flip — done.** `WinMain` now
  sets the renderer mode to `DX12` for `--renderer=dx12` and runs the actual
  game (no longer the standalone harness); `screenInitialize` brings up
  GraphicsCore. `D3drender.cpp`'s DX9 draw/device functions (`D3D_PIEPolygon`,
  `D3DDrawPoly`, `InitD3D`, `D3DReInit`, `D3DSetTranslucencyMode`,
  `D3DTestCooperativeLevel`, `ShutDownD3D`) early-out in DX12 mode, so the DX9
  immediate-mode draw path — the choke point all `pie_*` 3D rendering funnels
  through — is inert. The `DX12Renderer` standalone harness was superseded
  here and **deleted in the Phase 4 cleanup** (`Neuron/DX12Renderer.{h,cpp}`
  removed; its `d3d12`/`dxgi`/`dxguid` link pragmas moved to
  `DX12DrawLayer.cpp`).

  **This is the first runnable point.** `--renderer=dx12` will boot the game
  under DX12; the 2D UI renders through the DX12 path. Expect iteration:
  un-guarded DX9 entry points the title screen happens to touch will surface
  as crashes on first run and get guarded one by one (the DX9 game stays
  unaffected throughout — every change is mode-guarded).

**Touches:** 2a — DX12 draw layer only. 2b — `Renderer.cpp`. 2c-1 —
`Screen.cpp`. 2c-2 — DX12 draw layer, `Renderer.cpp`, `rendmode.h`, the widget
files, `TextDraw.cpp`, `WinMain.cpp`.
**Checkpoint:** 2c-1 — the harness drives the game display path under DX12.
2c-2 — `--renderer=dx12` boots to the title screen; menus render.
**Risk:** 2a low, 2b medium, 2c-1 medium, 2c-2 high (live-game surgery).

### Phase 3 — 3D world path (`pie_*` / `D3drender.cpp`)

**Goal:** campaign missions render under DX12.

- Route `D3D_PIEPolygon`, `D3DDrawPoly`, `pie_Draw*` and the rest of the
  `pie_*` 3D path through the DX12 draw layer instead of `IDirect3DDevice9`.
  `D3drender.cpp`'s direct `GetDevice()` is the last DX9 leak — remove it.
- Implement fog + vertex lighting in the 3D shaders; feed matrices from
  `Transform` as a constant buffer.
- Cover terrain, IMD models, effects, water, translucency
  (`D3DSetTranslucencyMode` → PSO blend permutations).

**Shader split (decided).** A separate shader per 3D content category, so each
is tunable independently for later optimization (DX12 wants a PSO per state
anyway):

- **`terrain`** — the terrain mesh.
- **`model`** — IMD models (droids, structures, objects).
- **`effects`** — additive / billboard particles.
- **`water`** — animated / blended water surface.

`terrain` and `model` start nearly identical (textured, vertex-lit, fogged)
but are kept separate from the outset so terrain (LOD, tile blending) and
models (instancing, team colour) can diverge without a later refactor. Shader
count and PSO count are separate axes: one shader still yields several PSOs
(blend / depth / cull permutations from `D3DSetTranslucencyMode`).

**GPU-transform decision (confirmed).** The DX9 path transforms and lights
every vertex on the CPU (`Transform::Project` + `lightDoFogAndIllumination`),
handing `D3D_PIEPolygon` pre-projected screen-space vertices. Phase 3 instead
moves transform onto the GPU: model-space vertices + the `Transform` modelview
matrix go to the vertex shader, which applies the *same* focal-length /
screen-centre projection maths the CPU did — expressed as a homogeneous
`SV_Position` so no separate projection matrix is needed and texturing stays
perspective-correct. Fog and lighting follow.

**Implementation sub-steps:**

- **3a — 3D draw infrastructure — done.** `DX12DrawLayer` gained a depth-tested
  world path: `World3DVertex` (model-space), the `Terrain_VS`/`Terrain_PS`
  shaders (GPU transform + projection), three depth-enabled PSOs (per blend
  mode, reusing the UI root signature), a per-frame world vertex buffer and a
  ring of per-draw constant-buffer slots, and the `SetWorldProjection` /
  `DrawWorldGeometry` (triangle-list) submission API. Not yet called — the game
  is unchanged; this is the buildable foundation 3b builds on.
- **3b — terrain — done.** `SVMESH` gained the model-space land-vertex
  position; `drawTiles` stores it in the projection loop and captures the
  terrain modelview matrix + projection scalars (`SetWorldProjection`).
  `drawTexturedTile` got a DX12 branch that builds each tile's two triangles
  from the stored model-space corners and submits them via
  `DrawWorldGeometry`. One draw call per tile for now (batching is a 3e
  optimisation). Checkpoint: a mission loads and terrain renders.
- **3c — IMD models — done.** `pie_Draw3DShape` got a DX12 branch that
  triangulates each polygon fan, batches the whole shape into one
  `DrawWorldGeometry` call against the object's modelview matrix, and maps
  the pie translucency flags to the blend mode. Texture animation and
  back-face culling are deferred to a later pass. Checkpoint: units and
  structures render.
- **3d — effects + water — done.** Effects already render through the 3c
  `pie_Draw3DShape` path (additive / translucent blend). The water surface
  and water-edge tiles got DX12 branches in `drawTerrainWaterTile` /
  `drawTerrainWEdgeTile`: `SVMESH` gained model-space water-vertex positions,
  and the geometry is submitted via `DrawWorldGeometry` (translucent surface,
  opaque edge). One world shader serves terrain, models, effects and water;
  the planned per-category shader split is deferred as a future optimisation.
- **3e — translucency / fog / GPU lighting parity pass — closed.**
  Deferred-transparent ordering and the SrcAlpha,One additive blend landed
  here (needed by the effects). GPU fog and the colour / lighting parity
  sweep were **dropped by project decision** — the DX9 fog/lighting look was
  not wanted, so DX12 does not reproduce it.

**Touches:** `D3drender.*`, `PieClip.cpp`, `Piedraw.cpp`, `PieState.cpp`,
`PieBlitFunc.cpp`, `Display3d.cpp`, the DX12 draw layer.
**Checkpoint:** `--renderer=dx12` loads a campaign mission; terrain, units,
structures, projectiles and effects render correctly; LAN multiplayer match
runs. Compare against DX9.
**Risk:** high — this is the bulk of the work.

### Phase 4 — Cutover and deletion — **done**

**Goal:** one renderer.

- **Cutover** — the renderer mode defaults to DX12 and the `--renderer`
  switch is gone; DX12 is unconditional.
- **DX9 branch collapse** — every `RenderMode::DX9` branch across the engine
  and game code was collapsed to unconditional DX12.
- **DX9 stack deleted** — `DX9Backend`, `IRenderBackend.h`, `D3drender`,
  `Dx6TexMan`, `Texd3d`, `Surface`, `Cursor`, `Dderror`, `TextureManager`,
  the DX9 `DDSTextureLoader`, `d3dmode`, the `d3d9.h` / `d3d9.lib` linkage,
  the DX9 structs in `piedef.h`, the `RenderMode` enum, and the
  `Graphics\Backends\DX9` project filter — all removed. The `Renderer`
  facade now sits directly on the DX12 draw layer.
- Folded-in cleanup (deferred here from the general modernization list):
  - **`pieMatrix.h` shim removal — done.** All `pie_Mat*` / `iV_Matrix*` /
    `*_TRANSLATE` call sites were ported to direct `Transform::` calls; the
    forwarding macros were deleted from `Transform.h` and `ivispatch.h`; the
    dead `pieMatrix.h` shim was removed (`RenderCompat.h`, its only includer,
    now pulls `Transform.h` directly).
  - The ~19 manual COM `->Release()` calls in DX9 renderer files
    (`DX9Backend.cpp`, `Surface.cpp`, `Texd3d.cpp`, `Screen.*`,
    `PieBlitFunc.cpp`) disappear with those files; no separate `com_ptr`
    conversion needed.

**Checkpoint:** full DX9 stack removed, game builds and runs DX12-only.
**Risk:** low (deletion), once Phase 3 has shipped.

---

## 4. Resolved decisions (was: open questions)

- **O1 — Minimum hardware: feature level 12.0.** Accepted. GPUs older than
  ~2015 are dropped; `Core::Startup` already requires FL 12.0.
- **O2 — Shader delivery: offline-compiled headers.** HLSL sources live in
  `Neuron/Shaders/`; the build compiles each to a C header (byte-array) in
  `Neuron/CompiledShaders/`, which the renderer `#include`s. No runtime
  compiler dependency. Implemented at the **start of Phase 1**, alongside the
  first real shaders (set up earlier would be empty scaffolding — the input
  layouts and root signature it depends on are Phase 1 design).
- **O3 — App model: Win32 now.** Confirmed. The migration drives `Core`
  directly from the Win32 path; `NeuronClient`/`ClientEngine`/`GameMain` (the
  UWP-style shell) is left untouched. Any WinRT/UWP move is a separate project
  after this migration.
- **O4 — MSAA / HDR: match DX9.** No MSAA, SDR. `Core::Startup` is called with
  default flags (no `ENABLE_HDR`, no `ALLOW_TEARING`).
- **O5 — x64: separate effort.** Confirmed. The DX12 work keeps x86 and x64
  configurations clean as it lands, but x64 enablement (blocked by the 32-bit
  audio mixer) is its own project.

## 5. Effort and sequencing

Phases 0–2 are the tractable half (device bring-up + 2D). Phase 3 is the
majority of the effort and the main risk. Phase 4 is mechanical once Phase 3
ships. Each phase is independently shippable because DX9 remains the default
until Phase 4 — the tree is never left with a broken renderer.
