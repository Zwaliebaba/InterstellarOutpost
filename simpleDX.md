# simpleDX — Plan to Simplify the DX9 Renderer

This plan describes how to reduce the complexity of the DirectX 9 renderer in
`Neuron/`, with a particular focus on the two problem areas the user called
out — **alpha blending** and **fog** — and the surrounding scaffolding that
makes them hard to reason about.

The scope is the DX9 backend only. DX12 is currently a stub
(`CreateDX12Backend` returns `nullptr` in `Neuron/DX9Backend.cpp:1325-1329`),
so the plan does not attempt to design around a future DX12 path; it just
keeps the existing `IRenderBackend` boundary intact.

---

## 1. Why the current code is hard to work with

Today there are **four** layers that all touch D3D9 state on different code
paths:

| Layer                                  | File(s)                                          | Owns state in                       |
| -------------------------------------- | ------------------------------------------------ | ----------------------------------- |
| Legacy PIE state cache                 | `Neuron/PieState.cpp`                            | `rendStates` (global `RENDER_STATE`)|
| Legacy DX9 globals                     | `Neuron/D3drender.cpp`                           | `g_sD3DGlob` (`DISP3D9GLOBALS`)     |
| New abstracted state cache (singleton) | `Neuron/RenderStateCache.h`                      | `RenderStateCache::Get().m_state`   |
| New backend facade                     | `Neuron/Renderer.cpp`, `Neuron/DX9Backend.cpp`   | `s_fogEnabled/s_fogColor`, PSO cache|

They keep their own duplicated copies of fog flags, blend mode, depth mode and
texture page. Worse, the *new* paths (`Renderer::SetBlendMode`,
`Renderer::SetFogEnabled`, the PSO cache in `DX9Backend`) issue **different**
D3D9 state to the *old* paths (`pie_SetBlendMode`,
`D3DSetTranslucencyMode`, `D3DEnableFog`) for the same logical operation.
That is the root cause of the "yellow fog over the scene" and
"yellow-boxed billboards" symptoms documented in `fix.md`.

Specific examples:

- `DX9Backend::ApplyPipelineState` (`Neuron/DX9Backend.cpp:835-866`) sets only
  `D3DRS_ALPHABLENDENABLE/SRCBLEND/DESTBLEND` and never touches the
  fixed-function texture-stage cascade — but `D3DSetTranslucencyMode`
  (`Neuron/D3drender.cpp:237-352`) **does** touch `D3DTSS_ALPHAOP`,
  `D3DTSS_COLOROP` and friends. So `pie_SetBlendMode(BlendMode::Additive)`
  vs `Renderer::SetBlendMode(BlendMode::Additive)` produce different pixels.
- `D3drender.cpp` keeps fog start/end in `g_sD3DGlob` (`14000.0f / 56000.0f`,
  `Neuron/D3drender.cpp:422-423`) and pushes them at init only.
  `DX9Backend::SetFogRange` (`Neuron/DX9Backend.cpp:1146-1154`) is a separate
  entry point that nobody on the legacy path calls. Result: there are two
  fog-range "truths" and the legacy one wins.
- `D3DEnableFog` keeps its own `static BOOL bEnableLast` cache
  (`Neuron/D3drender.cpp:189-205`) that is unaware of changes made through
  `DX9Backend::SetFogEnabled` or `Renderer::SetFogEnabled`. So the renderer
  can "turn fog off" through one API and the legacy cache will think it is
  still on, and refuse to push the next toggle.
- `D3DValidateDevice` (`Neuron/D3drender.cpp:219-235`) sets
  `D3DSetTranslucencyMode(TRANS_ALPHA)` then `(TRANS_ADDITIVE)` just to test
  caps and **leaves the device in `TRANS_ADDITIVE`**, while the PIE cache
  still thinks the default is `TRANS_DECAL`. First real draw therefore has
  to issue a redundant transition.
- `D3DSetTranslucencyMode` itself is 115 lines of hand-rolled per-state
  dirty checking with eight `static` variables (`bFirst`, `srcBlendLast`,
  `destBlendLast`, `dwAlphaOpLast`, etc.). It is the single most complex
  function in the renderer and the most fragile.

Plus, the "SOLE OWNER" comment at the top of `Neuron/DX9Backend.h:5` is
inaccurate: `D3drender.cpp` still pulls the device out of `Screen.cpp`
(`screenGetDevice()` at `Neuron/D3drender.cpp:528-535`) and caches it in
`g_sD3DGlob.pDevice`. There are at least three live pointers to the same
`IDirect3DDevice9`.

---

## 2. Goals

1. **One owner of D3D9 state** — `DX9Backend` — and one path from the game to
   that owner.
2. **One blend-mode table**, applied atomically. No per-state statics, no
   parallel texture-stage caches.
3. **One fog state**, pushed through a single function. Get rid of the
   `Sync...FromRenderer` round-tripping.
4. **Smaller surface area**: delete code that is not on any live path.
5. **No behavioural regressions** in the symptoms `fix.md` was solving
   (yellow tint, billboard boxes).

Non-goals: rewriting `Piedraw.cpp`/`Display3d.cpp` callers, replacing
fixed-function with shaders, building a DX12 backend.

---

## 3. Simplification plan

### Step 1 — Collapse the blend-mode pipeline

**Problem.** `pie_SetBlendMode`, `pie_SetRendMode → pie_SetTranslucencyMode`,
`Renderer::SetBlendMode` and `D3DSetTranslucencyMode` are four entry points
that all want to do the same thing. Each has its own cache.

**Action.**

- Make `pie_SetBlendMode` (`Neuron/PieState.cpp:572-601`) the **only** public
  entry point for blend mode. `Renderer::SetBlendMode`
  (`Neuron/Renderer.cpp:217-251`) becomes a thin forward to
  `pie_SetBlendMode`; remove its PSO-cache path (it produces wrong output for
  fixed-function pipeline anyway, see §1).
- Replace the body of `D3DSetTranslucencyMode`
  (`Neuron/D3drender.cpp:237-352`) with a lookup into a static table:

  ```cpp
  struct BlendStateRow {
      D3DBLEND src, dst;
      BOOL     blendEnable;
      DWORD    alphaOp, alphaArg1, alphaArg2;
      DWORD    colorOp, colorArg1, colorArg2;
  };
  static constexpr BlendStateRow kBlend[] = {
      /* TRANS_DECAL    */ { D3DBLEND_ONE,      D3DBLEND_ZERO,     FALSE, ... },
      /* TRANS_ALPHA    */ { D3DBLEND_SRCALPHA, D3DBLEND_INVSRCALPHA, TRUE, ... },
      /* TRANS_ADDITIVE */ { D3DBLEND_SRCALPHA, D3DBLEND_ONE,      TRUE, ... },
      /* TRANS_FILTER   */ { D3DBLEND_SRCALPHA, D3DBLEND_SRCCOLOR, TRUE, ... },
  };
  ```

  Apply the whole row in one go, gated by a single `static TRANSLUCENCY_MODE
  lastMode = TRANS_UNKNOWN`. The eight per-state statics disappear. Net
  delete: ~80 lines.

- Delete `pie_SetRendMode`'s `REND_*` cases that nobody hits in-game (the
  big switch at `Neuron/PieState.cpp:363-433`); audit shows only
  `REND_GOURAUD_TEX`, `REND_ALPHA_TEX`, `REND_ADDITIVE_TEX` and `REND_TEXT`
  are actually selected at runtime. The rest are dead branches.

### Step 2 — One fog path

**Problem.** Fog state is in `g_sD3DGlob`, in `rendStates`, in
`RenderStateCache::m_state`, and in `Renderer::s_fogEnabled/s_fogColor`. The
`pie_SyncFogStatusFromRenderer` / `pie_SyncFogColourFromRenderer` round-trip
exists *only* to paper over the duplication.

**Action.**

- `DX9Backend` becomes the single source of truth. Its public API
  (`SetFogEnabled`, `SetFogColor`, `SetFogRange`) already exists
  (`Neuron/DX9Backend.cpp:1130-1154`); add dirty-checking statics so the
  function is a no-op when state matches.
- Rewrite `pie_SetFogStatus` and `pie_SetFogColour` to call straight into
  `DX9Backend` (via `Renderer::SetFog*`). Delete `pie_SyncFog*FromRenderer`
  (`Neuron/PieState.cpp:303-310, 337-340`) and the corresponding calls in
  `Neuron/Renderer.cpp:256, 266`.
- Delete `D3DEnableFog` and `D3DSetFogColour` from `D3drender.cpp`. The two
  call sites in `InterstellarOutpost/Lighting.cpp` and
  `InterstellarOutpost/KeyBind.cpp` (per grep in §1 of the analysis) move to
  `Renderer::SetFogEnabled` / `Renderer::SetFogColor`.
- Move fog start/end out of `g_sD3DGlob` into `DX9Backend`, with sensible
  defaults set in `SetDefaultRenderStates`. `SetFogRange` then becomes the
  only writer. Fix the UB cast (`reinterpret_cast<DWORD*>(&float)` at
  `Neuron/DX9Backend.cpp:1151-1152`) by using `std::bit_cast<DWORD>(start)`.
- Decide once where fog factor comes from. Because all in-world geometry is
  pre-transformed TL vertices, D3D9 takes the fog factor from
  **per-vertex specular alpha** when `D3DRS_FOGTABLEMODE = D3DFOG_NONE`
  (see `fix.md`). Keep `D3DRS_FOGTABLEMODE = D3DFOG_NONE`, keep
  `D3DRS_FOGVERTEXMODE = D3DFOG_LINEAR`, and make
  `DX9Backend::SetDefaultRenderStates` the only place these are set.
  `Neuron/D3drender.cpp:476-484` should be deleted.

### Step 3 — One device, one init

**Problem.** `D3drender.cpp` mirrors the device pointer in `g_sD3DGlob` and
re-queries caps, and `D3drender.cpp::SetRenderState` overlaps with
`DX9Backend::SetDefaultRenderStates`. The two disagree on at least one
sampler state (`D3DSAMP_MIPFILTER`: `LINEAR` in `DX9Backend.cpp:361` vs
`NONE` in `D3drender.cpp:500`).

**Action.**

- Delete `DISP3D9GLOBALS` entirely (`Neuron/D3drender.cpp:25-45`). Replace
  every `g_sD3DGlob.pDevice` use with a call to
  `Renderer::GetDX9Backend()->GetDevice()` (already exists at
  `Neuron/DX9Backend.h:187`).
- Delete `D3DGetCaps` (`Neuron/D3drender.cpp:173-187`). Caps are already
  queried in `DX9Backend::QueryCapabilities`.
- Delete `SetRenderState` (`Neuron/D3drender.cpp:406-505`) and route
  `rend_InitD3D` through the existing `SetDefaultRenderStates`.
  The unused state fields (`bPerspCorrect`, `ShadeMode`, `bSubPixel`,
  `bDithering`, `bSpecular`, `bAntialiasing`) go away with `DISP3D9GLOBALS`.
- Delete `D3DValidateDevice` (`Neuron/D3drender.cpp:219-235`). Its side
  effect (leaving device in `TRANS_ADDITIVE`) is a bug, not a feature, and
  the cap warnings it emits are already covered by
  `BackendCaps::supportsHardwareTL`.
- Update the "SOLE OWNER" comment in `DX9Backend.h` so it is actually true,
  and gate the `screenGetDevice()` API so only `DX9Backend` can call it
  (move it into the backend's private init path).

### Step 4 — Drop `RenderStateCache.h` or make it the only cache

`RenderStateCache` (`Neuron/RenderStateCache.h`) is a complete state cache
that **nobody calls** — grep finds no `RenderStateCache::Get()` outside the
header. It either has to replace `rendStates` or be deleted.

**Recommendation: delete it.** Keeping the simpler `rendStates` + the new
`DX9Backend` dirty-checks is enough for fixed-function DX9. The
`RenderStateCache` design is built around a PSO model that only pays off in
DX12; bringing it back when DX12 lands is cheaper than maintaining a third
cache today.

### Step 5 — Tighten `DX9Backend` itself

These are smaller cleanups inside `DX9Backend.cpp` that come for free once
the above is done:

- **Dirty-check sampler state.** `SetSamplerState`
  (`Neuron/DX9Backend.cpp:888-905`) unconditionally re-issues 5 sampler
  states on every call. Cache the last `SamplerDesc` per slot and early-out
  on equality.
- **Fix FVF leak in `Draw3DPrimitivesImmediate`**
  (`Neuron/DX9Backend.cpp:1017-1038`). It calls `SetFVF(fvf3D)` and never
  restores. Track current FVF and restore on the next TL draw.
- **Replace `memcmp` PSO cache** (`Neuron/DX9Backend.cpp:799-814`). Padding
  bytes in `PipelineStateDesc` can be uninitialized, causing both false
  misses and false hits. Either `std::memset` the desc to zero in its
  constructor or write a field-by-field equality operator.
- **Honour the `vsync` parameter** in `Present`
  (`Neuron/DX9Backend.cpp:541-547`). Currently the present interval is
  baked in at `SetupPresentParams` and the bool argument is ignored. Either
  honour it or remove it from the interface.
- **Remove the misleading `m_inScene` guard.** `BeginFrame`/`EndFrame` are
  comments-only (`Neuron/DX9Backend.cpp:518-539`) and never actually call
  `BeginScene/EndScene`; the legacy `BeginSceneD3D` does that. Either fold
  Begin/End-scene into the backend (preferred, see Step 6) or drop the
  `m_inScene` flag and the early-out checks in the four immediate-mode draw
  functions that read it.

### Step 6 — Single Begin/End frame path

`Renderer::BeginFrame` calls `pie_GlobalRenderBegin` → `BeginSceneD3D` →
`pDevice->BeginScene`. `DX9Backend::BeginFrame` is a no-op. There are three
functions where one would do.

**Action.** Move `BeginScene/EndScene/Clear` into
`DX9Backend::BeginFrame/EndFrame` and have `pie_GlobalRenderBegin/End`
forward to `Renderer::BeginFrame/EndFrame`. Delete `BeginSceneD3D`,
`EndSceneD3D` and the `m_inScene` plumbing.

---

## 4. Suggested order of work (each step keeps the game runnable)

1. **Cut dead code first** (no behaviour change):
   `D3DValidateDevice`, `DISP3D9GLOBALS` unused fields, dead `REND_*`
   branches, `RenderStateCache.h`, `Draw3DPrimitivesImmediate` FVF leak.
2. **Unify fog** (Step 2). This is the change that should make `fix.md`'s
   workarounds unnecessary, because there is only one path that can write
   `D3DRS_FOGENABLE/COLOR` and it always agrees with `rendStates`.
3. **Collapse blend-mode pipeline** (Step 1). Replace
   `D3DSetTranslucencyMode` with the table-driven version; route
   `Renderer::SetBlendMode` through it.
4. **Collapse init / state defaults** (Step 3). Delete `SetRenderState`,
   `D3DGetCaps`; merge `rend_InitD3D` into `DX9Backend::Initialize`.
5. **Single Begin/End frame** (Step 6).
6. **Backend polish** (Step 5 remaining items: sampler dirty-check, PSO
   cache fix, vsync param, UB cast fix).

After each step: build and run, then visually check that the three problem
cases from `fix.md` are still correct — distant terrain has the intended
fog tint, billboards keep their textures, and HUD/translucent UI elements
do not pick up fog.

---

## 5. Expected outcome (rough line-count delta)

| File                       | Before | After (estimate) | Delta  |
| -------------------------- | ------ | ---------------- | ------ |
| `Neuron/D3drender.cpp`     |  578   |  ~220            | −358   |
| `Neuron/PieState.cpp`      |  606   |  ~470            | −136   |
| `Neuron/RenderStateCache.h`|  342   |    0 (deleted)   | −342   |
| `Neuron/Renderer.cpp`      |  693   |  ~620            |  −73   |
| `Neuron/DX9Backend.cpp`    | 1340   | ~1280            |  −60   |
|                            |        |                  | **−969** |

Roughly **a thousand lines** of DX9 plumbing disappears, and the remaining
code has one entry point per piece of state. Alpha blending and fog —
today's hot spots — collapse to a single table and a single setter each,
which is the smallest amount of code that can still produce correct
rendering for fixed-function D3D9.
