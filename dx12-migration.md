# dx12-migration.md — Renderer migration: DX9 → DirectX 12 (GraphicsCore)

Plan for replacing the legacy DirectX 9 renderer with a DirectX 12 renderer
built on `Neuron::Graphics::Core`. This is the authoritative plan for the
rendering work; `copilot-instructions.md` links here.

**Status:** planning. No migration phase has started. This document is for
review before execution.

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

### Phase 0 — Bring up GraphicsCore on the real window

**Goal:** prove device + swapchain + present on the actual game HWND.

- Add the `--renderer` switch and a `RendererKind` selector in `Screen.cpp`.
- When DX12 is selected: call `Core::Startup()` then `Core::SetWindow(hwnd, w,
  h)`; per frame call `Core::Prepare()`, clear the back buffer to a solid
  colour via the command list, `Core::ExecuteCommandList()`, `Core::Present()`.
- DX9 path untouched and still the default. The game does **not** render in
  DX12 mode yet — this phase only validates the device/present loop.
- Hook `Core::WindowSizeChanged` and device-lost (`HandleDeviceLost`) to the
  existing Win32 `WM_SIZE` / focus handling.

**Touches:** `Screen.cpp`, `WinMain.cpp` (message routing), project files (no
new files yet).
**Checkpoint:** launch with `--renderer=dx12` → window shows the clear colour,
resizes cleanly, exits cleanly; `--renderer=dx9` unchanged.
**Risk:** low. **Investigate first:** does `Core` need `CreateDeviceResources`
called explicitly, or does `Startup` cover it? Confirm FL 12.0 on the test GPU.

### Phase 1 — DX12 draw-layer infrastructure

**Goal:** the pieces every draw needs, with nothing drawing yet.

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
DDS loader? How are shaders expected to ship — precompiled `.cso` or runtime
DXC? Confirm `FrameResource.h` being `#include`d by `Resource_y.cpp` is an
unrelated name collision, not a real dependency.

### Phase 2 — 2D / UI path (the `Renderer` facade)

**Goal:** title screen, menus and HUD render under DX12.

- Implement the `Renderer::*` 2D operations on the DX12 draw layer (lines,
  blits, text, `BeginFrame`/`EndFrame`/`Present`). Keep every facade signature
  identical so the ~183 call sites do not change.
- 2D is the lower-risk half: pre-transformed vertices, no lighting, the `ui`
  shader and a handful of PSOs.

**Touches:** `Renderer.cpp` (DX12 routing behind the switch), the DX12 draw
layer.
**Checkpoint:** `--renderer=dx12` boots to the title screen; main menu and
in-game HUD elements render and are interactive. Compare pixel-for-pixel
against DX9.
**Risk:** medium.

### Phase 3 — 3D world path (`pie_*` / `D3drender.cpp`)

**Goal:** campaign missions render under DX12.

- Route `D3D_PIEPolygon`, `D3DDrawPoly`, `pie_Draw*` and the rest of the
  `pie_*` 3D path through the DX12 draw layer instead of `IDirect3DDevice9`.
  `D3drender.cpp`'s direct `GetDevice()` is the last DX9 leak — remove it.
- Implement fog + vertex lighting in the `world` shader; feed matrices from
  `Transform` as a constant buffer.
- Cover terrain, IMD models, effects, water, translucency
  (`D3DSetTranslucencyMode` → PSO blend permutations).

**Touches:** `D3drender.*`, `PieClip.cpp`, `Piedraw.cpp`, `PieState.cpp`,
`PieBlitFunc.cpp`, the DX12 draw layer.
**Checkpoint:** `--renderer=dx12` loads a campaign mission; terrain, units,
structures, projectiles and effects render correctly; LAN multiplayer match
runs. Compare against DX9.
**Risk:** high — this is the bulk of the work.

### Phase 4 — Cutover and deletion

**Goal:** one renderer.

- Flip the default to DX12; keep `--renderer=dx9` for one release as a fallback.
- After a stabilisation release, **delete** the DX9 stack: `DX9Backend.*`,
  `IRenderBackend.h`, `Renderer`'s backend indirection, `D3drender.*`,
  `Dx6TexMan.*`, `Texd3d.*`, the DX9 `DDSTextureLoader`, `d3d9`/`d3dx9`
  linkage, and the `Graphics\Backends\DX9` project filter.
- Collapse the `Renderer` facade directly onto the DX12 draw layer (no
  `IRenderBackend`).
- Folded-in cleanup (deferred here from the general modernization list):
  - Finish the `pieMatrix.h` shim removal — port the `pie_Mat*` call sites in
    `Geometry.cpp` / `MapDisplay.cpp` and the `iV_Matrix*` users to
    `Transform::`, then delete `pieMatrix.h` and the forwarding macros.
  - The ~19 manual COM `->Release()` calls in DX9 renderer files
    (`DX9Backend.cpp`, `Surface.cpp`, `Texd3d.cpp`, `Screen.*`,
    `PieBlitFunc.cpp`) disappear with those files; no separate `com_ptr`
    conversion needed.

**Checkpoint:** full DX9 stack removed, game builds and runs DX12-only.
**Risk:** low (deletion), once Phase 3 has shipped.

---

## 4. Open questions

- **O1 — Minimum hardware.** `Core` requires feature level **12.0**, which
  drops GPUs older than ~2015 that DX9 supported. Acceptable?
- **O2 — Shader delivery.** Precompiled `.cso` checked in / built by MSBuild,
  or runtime DXC compilation? Affects the Phase 1 build step.
- **O3 — App model.** `NeuronClient`/`ClientEngine`/`GameMain` is a UWP-style
  shell, currently dead. This plan drives `Core` from the Win32 loop and leaves
  that shell alone. Confirm the future WinRT/UWP move is a *separate* project
  after this migration, not interleaved with it.
- **O4 — MSAA / HDR.** `Core` exposes `ENABLE_HDR` and `ALLOW_TEARING`. Match
  DX9 (no MSAA, SDR) for parity, or adopt MSAA during Phase 3?
- **O5 — x64.** The renderer port does not block x64, but x64 has its own
  blocker (32-bit audio mixer). Keep the DX12 work x86 and x64 clean as it
  lands, but treat x64 as a separate effort.

## 5. Effort and sequencing

Phases 0–2 are the tractable half (device bring-up + 2D). Phase 3 is the
majority of the effort and the main risk. Phase 4 is mechanical once Phase 3
ships. Each phase is independently shippable because DX9 remains the default
until Phase 4 — the tree is never left with a broken renderer.
