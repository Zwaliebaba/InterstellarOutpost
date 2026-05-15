# simpleDX — DX9 Simplification Plan and Current Status

This document started as a cleanup plan for the DirectX 9 renderer in
`Neuron/`, focused on the two problem areas called out in the earlier
investigation: **alpha blending** and **fog**.

It now also records the **current implementation status** so the plan stays in
sync with the codebase.

Scope remains the DX9 path only. DX12 now has a stub implementation in
`Neuron/DX12Backend.cpp`, but the active factory path still returns `nullptr`
for DX12 in `Neuron/DX9Backend.cpp`, so the game still runs through DX9.

---

## 1. Current status summary

### Already done

The following parts of the original simplification plan are now implemented:

- **Blend-mode routing is unified at the public API level.**
  `Renderer::SetBlendMode()` now forwards directly to `pie_SetBlendMode()`.
  The renderer no longer tries to drive blend state through a separate PSO-only
  path for this case.
- **`D3DSetTranslucencyMode()` is table-driven.**
  The old hand-written per-state cache with many `static` variables is gone.
  The function now uses a compact blend-state table and applies the full row.
- **Fog writes flow through `Renderer` into `DX9Backend`.**
  `pie_SetFogStatus()` calls `Renderer::SetFogEnabled()`, and
  `pie_SetFogColour()` calls `Renderer::SetFogColor()`.
- **`Renderer` no longer keeps redundant fog shadow state.**
  PIE now remains the authoritative logical fog cache for gameplay-facing fog
  state and fog capability, while `DX9Backend` remains the hardware fog writer.
- **Fog range/defaults were moved into `DX9Backend`.**
  `DX9Backend::SetDefaultRenderStates()` now establishes fog defaults and
  `DX9Backend::SetFogRange()` uses `std::bit_cast<DWORD>(...)` instead of the
  old UB-prone float cast pattern.
- **Frame begin/end moved into `DX9Backend`.**
  `DX9Backend::BeginFrame()` now clears the Z buffer and calls `BeginScene()`,
  and `DX9Backend::EndFrame()` calls `EndScene()`.
- **Sampler state dirty-checking is in place.**
  `DX9Backend::SetSamplerState()` now caches the current sampler description
  per slot and early-outs on equality.
- **The immediate-mode 3D FVF restore bug is fixed.**
  `Draw3DPrimitivesImmediate()` restores the TL FVF after using the 3D FVF.
- **The PSO cache no longer relies on raw `memcmp`.**
  `GetOrCreatePipelineState()` now compares fields explicitly.
- **`Present(bool vsync)` now honors the parameter.**
  It updates the present interval and resets the device if the interval changes.
- **`RenderStateCache.h` appears to be gone.**
  The extra cache described in the original draft is no longer present in the
  workspace.
- **`Renderer::SetDepthMode()` now routes through PIE depth state.**
  DX9 fixed-function depth state now goes through `pie_SetDepthBufferStatus()`
  instead of using a separate Renderer-owned PSO path.
- **Legacy PIE depth and color-key state now write through `DX9Backend`.**
  `pie_SetDepthBufferStatus()` and `pie_SetColourKeyedBlack()` no longer depend
  on `D3drender.cpp` helper exports for those state changes.
- **`D3drender.cpp` no longer mirrors device ownership via `g_sD3DGlob`.**
  It now fetches the live D3D9 device from `DX9Backend` when it needs to issue
  legacy DX9 calls.
- **`DX9Backend.h` comments were updated to match reality.**
  The header now describes `DX9Backend` as the primary owner while legacy
  compatibility access remains in a few places.
- **`Screen.cpp` no longer caches duplicate D3D objects.**
  The dead pre-backend device-creation/setup path was removed, and `Screen.cpp`
  now keeps only backbuffer/depth format metadata plus the remaining non-device
  compatibility behavior.
- **Default alpha-test state now lives in `DX9Backend`.**
  `DX9Backend::SetDefaultRenderStates()` now owns the default
  `D3DRS_ALPHAFUNC`/`D3DRS_ALPHAREF` setup.
- **`rend_InitD3D()` is now a much smaller legacy helper shim.**
  It now mainly verifies device availability and initializes the legacy texture
  manager path.
- **`Screen.cpp` no longer exposes public D3D/device accessors.**
  The remaining direct device users in `Cursor.cpp` and `Surface.cpp` now query
  `DX9Backend` through `Renderer` directly.
- **`Texd3d.cpp` now queries `DX9Backend` directly.**
  The texture helper path no longer depends on legacy D3D accessors and instead
  uses `Renderer::GetDX9Backend()->GetDevice()` through a local helper.
- **The last public legacy device shim was removed.**
  `d3d_GetDevice()` and the already-unused `d3d_GetD3D()` surface are both now
  gone.
- **Renderer header/source comments were corrected to match reality.**
  `DX9Backend.h` no longer claims to be the only file that includes `d3d9.h`
  (seven rendering headers do), and the `D3drender.cpp` banner no longer claims
  to handle D3D9 device initialization (it does not — the device is owned by
  `DX9Backend`).
- **`Renderer` is now stateless for fog (Step 2).**
  `Renderer` no longer keeps `s_fogColor` / `s_fogEnabled`. `IRenderBackend`
  gained `GetFogEnabled()` / `GetFogColor()`, and the backend's fog cache is
  the single source of truth. `Renderer::SetFog*` are pure forwards (the
  fog-cap colour conversion in `SetFogColor` is a stateless pure function);
  `GetFogColor()` / `IsFogEnabled()` read back from the backend.
  `DX9Backend::SetFogEnabled` / `SetFogColor` now cache unconditionally and
  only gate the device write on device readiness, so a fog value set before
  the device exists is no longer dropped (`SetDefaultRenderStates()` re-applies
  it on device create and reset).

### Still not done

The renderer is simpler than before, but it is **not yet at the final target**.
The main remaining issues are:

- **`D3drender.cpp` still owns part of the live DX9 path.**
  The file still hosts the live legacy helpers `InitD3D()`, `ShutDownD3D()`,
  `D3DDrawPoly()`, `D3D_PIEPolygon()`, `D3DSetTranslucencyMode()`,
  `D3DSetTexelOffsetState()`, `D3DReInit()`, and `D3DTestCooperativeLevel()`,
  plus the smaller `rend_InitD3D()` shim. They now fetch the device from
  `DX9Backend` instead of mirroring ownership locally, but the helper surface
  has not yet been folded into `DX9Backend`.
- **`rend_InitD3D()` still exists, but it is now much smaller.**
  It still initializes the legacy texture-manager path, but the alpha-test
  defaults and fog-range defaults are no longer owned there.
- **The public/device compatibility surface is now much smaller.**
  `screenGetDevice()` and `d3d_GetDevice()` have both been removed. The
  remaining work is about shrinking legacy helper code, not preserving public
  device access shims.

---

## 2. What changed relative to the original draft

Several assumptions in the original plan are now stale:

- The document originally described `DX9Backend::BeginFrame()` as a no-op.
  That is no longer true.
- The document originally called out `RenderStateCache.h` as a live extra cache.
  It does not appear to exist anymore.
- The document originally treated `D3DSetTranslucencyMode()` as the most complex
  state function in the renderer. That specific function has already been
  simplified substantially.
- The document originally described `Present(bool vsync)` as ignoring its
  argument. It now uses the `vsync` parameter.
- The document originally assumed remaining fog call sites would have to be
  moved out of older gameplay code. In the current code, `KeyBind.cpp` already
  uses `Renderer::SetFogEnabled()` / `Renderer::SetFogColor()`.
- The document originally treated `D3drender.cpp` device mirroring as still
  active. That is no longer true: the legacy DX9 helpers now query the live
  device from `DX9Backend` instead.
- The document originally described `Renderer` as keeping more fog shadow state
  than it does now. The fog-enabled shadow cache has been removed, and the fog
  capability gate now comes from PIE instead of a duplicate Renderer flag.
- The document originally assumed `Screen.cpp` still owned a fallback D3D9
  creation/setup path. That dead setup code has now been removed.
- The document originally treated `rend_InitD3D()` as owning more backend
  defaults than it does now. It has been reduced to a smaller legacy helper
  initialization step.
- The document originally described `screenGetDevice()` as still being part of
  the live compatibility surface. That accessor has now been removed.
- The document originally treated `d3d_GetDevice()` as the last required public
  DX9 device shim. `Texd3d.cpp` has now been modernized off that path, and the
  shim has been removed.

So the plan below is now a **re-baselined remaining-work plan**, not a full
from-scratch proposal.

---

## 3. Remaining simplification targets

### Step 1 — Finish device ownership cleanup

**Goal:** make `DX9Backend` the real owner of the D3D9 device, not just the
main wrapper around it.

**Remaining work:**

- Revisit the remaining `Screen.cpp` compatibility surface once backdrop/present
  paths are narrowed enough to remove or internalize more of it safely.
- Keep reducing legacy helper code that still reaches the device through
  `D3drender.cpp` internals.

**Why it still matters:** until this is done, ownership is clearer than it was,
but not exclusive.

### Step 2 — Make fog ownership explicit — DONE

**Goal:** one authoritative place for fog state.

**Outcome:**

- `DX9Backend`'s fog cache (`m_fogColor` / `m_fogEnabled`) is now the single
  source of truth. `IRenderBackend` exposes `GetFogEnabled()` / `GetFogColor()`.
- `Renderer` is stateless for fog: `s_fogColor` / `s_fogEnabled` are gone,
  `SetFog*` are pure forwards, and `GetFogColor()` / `IsFogEnabled()` read the
  backend.
- `DX9Backend::SetFogEnabled` / `SetFogColor` cache unconditionally and gate
  only the device write on readiness; `SetDefaultRenderStates()` re-applies the
  cache on device create and reset.
- PIE keeps fog capability (`pie_SetFogCap` / `pie_GetFogCap` / `pie_EnableFog`)
  and the gameplay-facing logical gate. `Renderer::SetFogCapability()` /
  `EnableFog()` are left as thin stateless conveniences over the PIE calls.

**Note:** the fog-cap colour conversion lives in `Renderer::SetFogColor` (moved
there by an earlier step). It is a stateless pure function, so it does not
conflict with "`Renderer` stateless for fog"; it was left in place rather than
moved back into PIE.

### Step 3 — Shrink `D3drender.cpp` to low-level drawing only

**Goal:** leave `D3drender.cpp` as a thin legacy interop layer, not a second
renderer implementation.

**Remaining work:**

- Keep only low-level draw helpers that are still needed.
- Continue moving any remaining initialization/default-state responsibilities
  out of `D3drender.cpp`.
- Re-check the remaining lifecycle/reinit helpers and any other state helpers
  that still belong to `D3drender.cpp` rather than `DX9Backend`.

### Step 4 — Reconcile fixed-function state and backend PSO state

**Goal:** avoid split ownership between legacy fixed-function state and the
newer backend state objects.

**Current status:** blend-mode routing is already corrected, and depth mode now
routes through the legacy PIE path for DX9 fixed-function correctness, but some
other state still has mixed paths depending on the caller.

**Remaining work:**

- Continue auditing other `Renderer` state setters against the actual
  fixed-function path.
- Ensure any state exposed through `Renderer` produces the same device state as
  the legacy PIE path when running on DX9.

### Step 5 — Clean up public API/comments to match reality

**Goal:** make the code say what it actually does.

**Done:**

- `DX9Backend.h` and the `D3drender.cpp` banner comment have been corrected
  (the false "only d3d9.h includer" and "handles device initialization"
  claims are gone).

**Remaining work:**

- `docs/Graphics_DX9_Rationalization_Plan.md` still lists `RenderStateCache.h`
  as a file to keep; that file no longer exists. Update or retire that doc.

---

## 4. Recommended next order of work

1. ~~**Collapse the remaining fog compatibility layer**~~ — done (Step 2).
2. **Reduce the remaining `D3drender.cpp` compatibility layer**
   Leave only the helpers that are still genuinely needed.
3. **Audit other `Renderer` state setters for DX9 correctness**
   Especially state that can diverge from the fixed-function path.
4. **Revisit remaining `Screen.cpp` compatibility behavior**
   Narrow or internalize any non-device compatibility paths that are still wider
   than necessary.
5. **Do a final documentation/comment pass**
   Align source comments and docs with the code that now exists.

---

## 5. Practical validation after each renderer cleanup

After each step, build and run, then visually verify the three problem cases
that motivated this work:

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

## 6. Bottom line

The renderer has already moved a meaningful distance toward the original goal.
The biggest wins are already in place:

- blend-mode routing is unified,
- translucency setup is table-driven,
- fog hardware writes go through `DX9Backend`,
- frame begin/end lives in `DX9Backend`,
- several backend correctness issues are fixed.

What remains is mostly **surface-area reduction and ownership cleanup of the
remaining legacy helpers**: narrowing the remaining `D3drender.cpp`
compatibility surface, revisiting any oversized `Screen.cpp` compatibility
behavior, and finishing the last fog-ownership simplification work.
