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
- **`Renderer` no longer keeps a redundant fog-enabled shadow cache.**
  PIE now remains the authoritative logical fog cache for gameplay-facing fog
  state, while `DX9Backend` remains the hardware fog writer.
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
- **`D3drender.cpp` no longer mirrors device ownership via `g_sD3DGlob`.**
  It now fetches the live D3D9 device from `DX9Backend` when it needs to issue
  legacy DX9 calls.
- **`DX9Backend.h` comments were updated to match reality.**
  The header now describes `DX9Backend` as the primary owner while legacy
  compatibility access remains in a few places.

### Still not done

The renderer is simpler than before, but it is **not yet at the final target**.
The main remaining issues are:

- **`D3drender.cpp` still owns part of the live DX9 path.**
  `D3DDrawPoly()`, `D3DSetColourKeying()`, `D3DSetDepthWrite()`,
  `D3DSetDepthCompare()`, `D3DReInit()`, and `rend_InitD3D()` are all still in
  use, even though they now fetch the device from `DX9Backend` instead of
  mirroring ownership locally.
- **Device access is still available outside `DX9Backend`.**
  `screenGetDevice()` and related helpers remain public in `Neuron/Screen.cpp`.
  That means `DX9Backend` is not yet the sole owner in practice.
- **Fog ownership is improved but not fully collapsed.**
  Hardware fog state is written by `DX9Backend`, PIE remains the authoritative
  logical fog cache, and `Renderer` still keeps the fog-capability gate used by
  existing gameplay paths.
- **`Renderer::SetFogColor()` still round-trips through PIE.**
  It intentionally calls back into `pie_SetFogColour()` to preserve legacy fog
  capability behavior before the backend writes the final hardware fog color.
  This is simpler than before, but it is not yet a pure single-source-of-truth
  model.
- **`rend_InitD3D()` still performs backend-adjacent initialization.**
  It still initializes the texture manager, sets alpha-test defaults, and pushes
  the default fog range.
- **`screenGetDevice()` is now a backend forwarder, not a true removal.**
  The duplication is smaller than before, but the public surface area remains.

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
  than it does now. The fog-enabled shadow cache has been removed.

So the plan below is now a **re-baselined remaining-work plan**, not a full
from-scratch proposal.

---

## 3. Remaining simplification targets

### Step 1 — Finish device ownership cleanup

**Goal:** make `DX9Backend` the real owner of the D3D9 device, not just the
main wrapper around it.

**Remaining work:**

- Reduce or eliminate public `screenGetDevice()` / `screenGetD3D()` style APIs.
- Move any backend-default render-state setup that still lives in
  `rend_InitD3D()` into `DX9Backend` where practical.
- Revisit `Screen.cpp` legacy compatibility globals once backdrop/present paths
  are narrowed enough to remove them safely.

**Why it still matters:** until this is done, ownership is clearer than it was,
but not exclusive.

### Step 2 — Make fog ownership explicit

**Goal:** one authoritative place for fog state.

**Current situation:**

- PIE owns gameplay-facing fog enable/color state.
- `Renderer` still owns the fog-capability gate used by existing callers.
- `DX9Backend` owns actual D3D fog render-state writes and fog range.

**Remaining work:**

- Keep PIE authoritative for fog-cap conversion and gameplay-facing fog state.
- Continue trimming `Renderer` fog responsibilities so it is only a thin bridge
  plus the compatibility capability gate.
- Decide whether the remaining capability gate belongs in `Renderer` or should
  move fully into legacy PIE-facing code.

**Recommended direction:** keep legacy fog-cap translation in PIE, but make
`DX9Backend` the only hardware writer and keep `Renderer` stateless for fog.

### Step 3 — Shrink `D3drender.cpp` to low-level drawing only

**Goal:** leave `D3drender.cpp` as a thin legacy interop layer, not a second
renderer implementation.

**Remaining work:**

- Keep only low-level draw helpers that are still needed.
- Move initialization/default-state responsibilities out.
- Re-check whether color keying and depth helpers should stay as free functions
  or become backend methods.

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

**Remaining work:**

- Update comments in `DX9Backend.h` and related files so they do not overclaim
  sole ownership while public device accessors still exist elsewhere.
- Remove stale references in docs and comments to already-deleted caches or old
  no-op frame behavior.

---

## 4. Recommended next order of work

1. **Finish Screen/DX9 ownership cleanup**
   Trim public device accessors and reduce `Screen.cpp` compatibility globals.
2. **Collapse the remaining fog compatibility layer**
   Keep legacy fog-cap behavior, but further narrow `Renderer` to a thin bridge.
3. **Move remaining init/default-state work out of `rend_InitD3D()`**
   Let `DX9Backend` own backend defaults completely.
4. **Audit other `Renderer` state setters for DX9 correctness**
   Especially state that can diverge from the fixed-function path.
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

What remains is mostly **ownership cleanup and surface-area reduction**:
trimming the remaining public device access, narrowing `Screen.cpp`
compatibility state, and finishing the fog-ownership cleanup.
