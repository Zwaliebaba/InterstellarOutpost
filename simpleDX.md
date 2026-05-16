# simpleDX — DX9 Simplification Plan (Finalized)

This document began as a cleanup plan for the DirectX 9 renderer in `Neuron/`,
focused on the two problem areas called out in the earlier investigation:
**alpha blending** and **fog**.

All five planned steps are now complete. This is the **final record** of the
work: what was simplified, how each step was resolved, and what legacy surface
intentionally remains.

Scope was the DX9 path only. DX12 has a stub implementation in
`Neuron/DX12Backend.cpp`, but the active factory path still returns `nullptr`
for DX12 in `Renderer.cpp`, so the game runs through DX9.

---

## 1. Completed work

### Blend / translucency

- **Blend-mode routing is unified at the public API level.**
  `Renderer::SetBlendMode()` forwards directly to `pie_SetBlendMode()`. The
  renderer no longer drives blend state through a separate PSO-only path.
- **`D3DSetTranslucencyMode()` is table-driven.**
  The old hand-written per-state cache with many `static` variables is gone.
  The function uses a compact blend-state table and applies the full row.
- **The immediate-mode 3D FVF restore bug is fixed.**
  `Draw3DPrimitivesImmediate()` restores the TL FVF after using the 3D FVF.
- **Default alpha-test state lives in `DX9Backend`.**
  `DX9Backend::SetDefaultRenderStates()` owns the default
  `D3DRS_ALPHAFUNC` / `D3DRS_ALPHAREF` setup.

### Fog

- **Fog writes flow through `Renderer` into `DX9Backend`.**
  `pie_SetFogStatus()` calls `Renderer::SetFogEnabled()`, and
  `pie_SetFogColour()` calls `Renderer::SetFogColor()`.
- **`Renderer` is stateless for fog.**
  `Renderer` no longer keeps `s_fogColor` / `s_fogEnabled`. `IRenderBackend`
  exposes `GetFogEnabled()` / `GetFogColor()`, and the backend's fog cache is
  the single source of truth. `Renderer::SetFog*` are pure forwards (the
  fog-cap colour conversion in `SetFogColor` is a stateless pure function);
  `GetFogColor()` / `IsFogEnabled()` read back from the backend.
- **`DX9Backend` caches fog unconditionally.**
  `DX9Backend::SetFogEnabled` / `SetFogColor` cache the value and only gate the
  device write on device readiness, so a fog value set before the device
  exists is no longer dropped. `SetDefaultRenderStates()` re-applies the cache
  on device create and reset.
- **Fog range/defaults moved into `DX9Backend`.**
  `DX9Backend::SetDefaultRenderStates()` establishes fog defaults and
  `DX9Backend::SetFogRange()` uses `std::bit_cast<DWORD>(...)` instead of the
  old UB-prone float cast pattern.
- **PIE keeps fog capability.**
  PIE remains the authoritative logical cache for gameplay-facing fog state and
  fog capability (`pie_SetFogCap` / `pie_GetFogCap` / `pie_EnableFog`).
  `Renderer::SetFogCapability()` / `EnableFog()` are thin stateless
  conveniences over the PIE calls.

### Device / lifecycle ownership

- **`DX9Backend` is the sole owner of the D3D9 device.**
  All public device shims (`screenGetDevice()`, `d3d_GetDevice()`,
  `d3d_GetD3D()`) have been removed.
- **`D3drender.cpp` no longer mirrors device ownership.**
  It fetches the live D3D9 device from `DX9Backend` when it needs to issue
  legacy DX9 calls.
- **`Screen.cpp` no longer caches duplicate D3D objects.**
  The dead pre-backend device-creation/setup path was removed; `Screen.cpp`
  keeps only backbuffer/depth format metadata plus non-device display
  behavior.
- **`Texd3d.cpp` and the remaining direct device users query `DX9Backend`.**
  `Texd3d.cpp`, `Cursor.cpp`, and `Surface.cpp` go through
  `Renderer::GetDX9Backend()->GetDevice()` instead of legacy accessors.
- **Frame begin/end lives in `DX9Backend`.**
  `DX9Backend::BeginFrame()` clears the Z buffer and calls `BeginScene()`;
  `DX9Backend::EndFrame()` calls `EndScene()`.
- **`Present(bool vsync)` honors its parameter.**
  It updates the present interval and resets the device if the interval
  changes.

### State correctness

- **Sampler-state dirty-checking is in place.**
  `DX9Backend::SetSamplerState()` caches the current sampler description per
  slot and early-outs on equality.
- **The PSO cache no longer relies on raw `memcmp`.**
  `GetOrCreatePipelineState()` compares fields explicitly.
- **`Renderer::SetDepthMode()` routes through PIE depth state.**
  DX9 fixed-function depth state goes through `pie_SetDepthBufferStatus()`.
- **Legacy PIE depth and color-key state write through `DX9Backend`.**
  `pie_SetDepthBufferStatus()` and `pie_SetColourKeyedBlack()` no longer depend
  on `D3drender.cpp` helper exports.
- **`Renderer::SetBilinearFilter()` routes through PIE.**
  It now calls `pie_SetBilinear()` unconditionally, so it cannot diverge from
  `GetBilinearFilter()` (which reads `pie_GetBilinear()`) or from the DX9
  fixed-function sampler path. The previous backend-only `SetSamplerState`
  branch — which left `pie_GetBilinear()` stale — is gone.

### Surface-area reduction

- **`D3drender.cpp` is now a thin legacy interop layer.**
  The dead NVIDIA texel-offset hack (`TEXEL_OFFSET_256`, `g_fTextureOffset`,
  `g_bTexelOffsetOn`, `D3DSetTexelOffsetState()`) is gone, along with its
  `Config.cpp` call site and `d3drender.h` declaration. The `D3DSetTexelOffsetState`
  setter only ever wrote a flag that was never read.
- **`rend_InitD3D()` is gone.**
  The legacy helper shim was folded into `InitD3D()`.
- **`RenderStateCache.h` is gone.**
  The extra state cache from the original draft no longer exists in the
  workspace. The stale references to it in
  `docs/Graphics_DX9_Rationalization_Plan.md` have been removed.

### Comments and tracing

- **Header/source comments match reality.**
  `DX9Backend.h` no longer claims to be the only file that includes `d3d9.h`;
  the `D3drender.cpp` banner no longer claims to handle device initialization.
- **Investigation debug traces removed.**
  The temporary `DebugTrace` instrumentation added while diagnosing the
  alpha/fog bugs has been removed: the per-mode trace and its throttle
  machinery in `D3DSetTranslucencyMode()`, and the flag-strip /
  additive-downgrade / one-shot "FIRST-SEEN" diagnostics in
  `pie_Draw3DShape()`. Standard lifecycle/error logging is kept.

---

## 2. Step outcomes

### Step 1 — Device ownership cleanup — DONE

`DX9Backend` is the sole owner of the D3D9 device. Every other renderer file
(`D3drender.cpp`, `Screen.cpp`, `Texd3d.cpp`, `Cursor.cpp`, `Surface.cpp`)
fetches the device through `DX9Backend` and never owns or mirrors it. All
public device-accessor shims have been removed.

### Step 2 — Fog ownership — DONE

`DX9Backend`'s fog cache (`m_fogColor` / `m_fogEnabled`) is the single source
of truth for hardware fog. `Renderer` is stateless for fog. PIE keeps the
gameplay-facing logical fog gate and fog capability.

### Step 3 — Shrink `D3drender.cpp` — DONE

`D3drender.cpp` is now a thin legacy interop layer: the low-level draw helpers
(`D3DDrawPoly`, `D3D_PIEPolygon`, `D3DSetTranslucencyMode`) plus legacy
lifecycle/device-lost recovery (`InitD3D` / `ShutDownD3D`, `D3DReInit` /
`D3DTestCooperativeLevel`). The dead texel-offset feature and the
`rend_InitD3D()` shim are gone.

### Step 4 — Fixed-function vs backend PSO state — DONE

Every `Renderer` state setter routes through the legacy PIE / fixed-function
path on DX9, consistent with its read-back accessor:

- blend → `pie_SetBlendMode()`
- depth → `pie_SetDepthBufferStatus()`
- bilinear → `pie_SetBilinear()`
- fog → `DX9Backend` (single owner; PIE keeps the logical gate)

The last split path (`SetBilinearFilter` writing the backend sampler directly
while `GetBilinearFilter` read PIE) has been removed.

### Step 5 — Comments and docs match reality — DONE

`DX9Backend.h` and the `D3drender.cpp` banner were corrected earlier. The stale
`RenderStateCache.h` references in `docs/Graphics_DX9_Rationalization_Plan.md`
have now been removed.

---

## 3. Accepted final state

Some legacy surface intentionally remains — removing it would not simplify the
renderer, it would just move complexity into a worse place:

- **`D3drender.cpp` legacy helpers stay.**
  `InitD3D` / `ShutDownD3D` drive the legacy `dx6` texture manager, and
  `D3DReInit` / `D3DTestCooperativeLevel` handle alt-tab device-lost recovery
  (called from `WinMain.cpp`). Folding these into `DX9Backend` would pull
  legacy PIE and texture-manager dependencies into the otherwise clean
  backend. They are kept as the thin interop layer Step 3 asked for.
- **`Screen.cpp` keeps its display responsibilities.**
  Backbuffer/depth format metadata, backdrop rendering, present/flip, and
  window-mode toggling are genuine display-system work, not device ownership.
- **The `Renderer` 2D-draw and PSO facade methods stay.**
  `DrawLine` / `DrawFilledBox` / `GetOrCreatePipelineState` and friends are
  part of the API-agnostic facade kept for the future DX12 path. The game
  currently still calls the `pie_*` primitives directly.

---

## 4. Validation checklist

The renderer was simplified but not built or run in this environment. Before
shipping, build and run, then visually verify the three problem cases that
motivated this work:

- distant terrain keeps the intended fog tint,
- billboards/effects keep their textures without boxed borders,
- HUD and translucent UI do not pick up world fog.

Also re-check:

- fog toggle hotkeys,
- fog color toggle hotkeys,
- device reset / alt-tab recovery,
- alpha-tested textured passes,
- additive effects.

---

## 5. Bottom line

The DX9 simplification plan is complete. Blend-mode routing is unified,
translucency setup is table-driven, fog has a single owner, frame begin/end
lives in `DX9Backend`, device ownership is exclusive, and the legacy
`D3drender.cpp` surface is down to a thin interop layer. The temporary
debugging traces are gone, and the docs no longer reference files that were
deleted. What remains is intentional legacy interop, documented above.
