# Plan: Fix yellow fog tint and yellow-box billboards (Option B — hardware fog only)

## Context recap (from `fix.md` + user answers)

- **Root cause.** Two parallel fog implementations are colliding. The legacy
  PIE API (`pie_SetFogStatus`, `pie_SetFogColour`) mutates only the in-process
  `rendStates` struct in [Neuron/PieState.cpp](Neuron/PieState.cpp), while the
  new Renderer API (`Renderer::SetFogEnabled`, `Renderer::SetFogColor`)
  actually pushes to `D3DRS_FOGENABLE` / `D3DRS_FOGCOLOR` on the device. The
  3D pass enables hardware fog and never clears it, and
  `lightDoFogAndIllumination()` keeps writing the fog colour into the
  per-vertex specular RGB — feeding the GPU two fog sources at once.
- **User answers driving this plan:**
  1. Screenshot is `CAM_1A` (Arizona campaign, early mission, mission timer
     `00:03`). The yellow-tan haze is the Arizona script's fog colour
     applied through hardware fog and being re-tinted in software via
     specular RGB. The "yellow boxes" are visible on every animated
     billboard.
  2. `D3DRS_SPECULARENABLE = FALSE` (Neuron/D3drender.cpp:446) was a debug
     artifact — it is intentional to keep, not to revert. This rules out
     Option A from `fix.md` (which required re-enabling specular addition).
  3. No custom shaders or post-process stages; the pipeline is pure
     fixed-function D3D9 with FVF `D3D9_FVF_TLVERTEX`.
  4. The affected billboards are specifically the **animated** ones
     (`iV_IMD_TEXANIM` polys driven through `pTexAnim` in
     `Neuron/Piedraw.cpp:540-568`). This means the secondary
     atlas-frames-per-line bug (`framesPerLine = 256 / textureWidth`) is in
     scope and must be addressed alongside the fog fix.

## Goals

1. The 3D scene renders without a uniform tint. Fog is driven exclusively by
   the hardware fixed-function fog pipeline, gated on the per-vertex
   specular alpha that `lightDoFogAndIllumination()` already computes.
2. Additive and translucent draws (effects, billboards) are rendered with
   `D3DRS_FOGENABLE = FALSE` so their src colour is not pre-lerped toward
   the fog colour before being added to the framebuffer.
3. The legacy `pie_SetFogStatus` / `pie_SetFogColour` call sites continue
   to work without rewriting them, by routing them through the new
   Renderer/backend path.
4. Animated `pTexAnim` billboards sample the right tile of their atlas
   regardless of texture width.

## Non-goals

- Removing `lightDoFogAndIllumination()` or the legacy fog state cache.
- Touching the DX12 backend stub.
- Reworking the bucket / sort path.
- Changing fog parameters / curves / `FOG_START` / `FOG_RATE`.

## Sequenced implementation steps

Each step is independently buildable and visually testable. Land them in
order; after every step the game should still run.

### Step 1 — Route the legacy PIE fog API through the Renderer

This is the foundation. Without it, the calls in `Piedraw.cpp` that try to
disable fog around additive/translucent draws are no-ops and Steps 2–4
cannot do their job.

Edit [Neuron/PieState.cpp](Neuron/PieState.cpp):

- `pie_SetFogStatus(BOOL val)` — after updating `rendStates.fog`, call
  `Renderer::SetFogEnabled(rendStates.fog)`. Preserve the existing gating
  on `rendStates.fogEnabled` (so when the capability is off, the device
  fog also stays off).
- `pie_SetFogColour(UDWORD colour)` — after updating `rendStates.fogColour`
  (including the `FOG_CAP_GREY` / `FOG_CAP_NO` translation), call
  `Renderer::SetFogColor(rendStates.fogColour)` so the device state
  follows the legacy state.

Edit [Neuron/Renderer.cpp](Neuron/Renderer.cpp:253-279):

- `Renderer::SetFogEnabled` and `Renderer::SetFogColor` already forward to
  the backend. **Guard against recursion** introduced by Step 1: drop the
  `pie_SetFogStatus(enable)` / `pie_SetFogColour(color)` fallback branches
  (the `else` arms that fire when `s_pBackend` is null). Those branches
  would now re-enter `Renderer::SetFog*` from `pie_SetFog*` and infinite-
  loop. The fallback is unreachable under DX9 anyway (the backend is
  always non-null while we are in a frame).

Edit [Neuron/RenderCompat.h](Neuron/RenderCompat.h:50-55):

- Leave the commented-out `#define pie_SetFogStatus(e) Renderer::SetFogEnabled(e)`
  macros disabled. We are wiring the two APIs together inside
  `PieState.cpp` instead, which keeps the legacy function call surface
  intact for callers that take their address or inspect `rendStates.fog`
  afterwards.

Acceptance for Step 1:

- A breakpoint in `DX9Backend::SetFogEnabled` is hit when
  `pie_SetFogStatus(FALSE)` runs from `Piedraw.cpp`.
- The yellow tint changes visibly the moment you cross a `pie_ADDITIVE`
  draw (because hardware fog now actually toggles off mid-frame). It is
  fine if the scene still looks wrong — Steps 2–4 finish the job.

### Step 2 — Stop writing fog RGB into per-vertex specular

With hardware fog driving the tint, `lightDoFogAndIllumination()` must stop
also baking the fog colour into specular RGB; otherwise we get the tint
twice on terrain/units (once in the vertex, once again from the
`D3DRS_FOGCOLOR` lerp) — and even with `D3DRS_SPECULARENABLE = FALSE`, the
vertex still costs us a write we then have to argue about.

Edit [InterstellarOutpost/Lighting.cpp](InterstellarOutpost/Lighting.cpp:625-631)
in `lightDoFogAndIllumination()`:

- Keep `specular.byte.a = fog;` — this is what fixed-function fog reads
  for pre-transformed vertices when `D3DRS_FOGTABLEMODE = D3DFOG_NONE`.
- Set `specular.byte.r = specular.byte.g = specular.byte.b = 0;` instead
  of pre-multiplying with `fogColour.byte.*`. The device combines the
  alpha factor with `D3DRS_FOGCOLOR` itself.
- Keep the brightness recompute (`brightness = pie_ByteScale(256 - fog, brightness);`)
  unchanged. The diffuse darkening still belongs on the vertex.

Acceptance for Step 2:

- Inspect a terrain vertex in PIX (or a debug dump): specular alpha grows
  with distance, RGB stays 0.
- The over-saturated yellow tint near the camera disappears; fog now only
  shows in the distance and is whatever `D3DRS_FOGCOLOR` is set to.

### Step 3 — Bracket effect draws with explicit fog-disable

Belt-and-braces: even though Step 1 now makes `pie_SetFogStatus(FALSE)`
push to the device, the additive/translucent paths in `pie_Draw3DShape`
should also call `Renderer::SetFogEnabled(FALSE)` directly. Doing it both
ways makes the intent obvious and survives someone later cleaning up the
legacy calls.

Edit [Neuron/Piedraw.cpp](Neuron/Piedraw.cpp:130-170) inside
`pie_Draw3DShape`:

- `pie_ADDITIVE` branch (around line 134): keep the existing
  `pie_SetFogStatus(FALSE);` (now effective). It already zeros
  `specular.argb` — leave that.
- `pie_TRANSLUCENT` branch (around line 147): same.
- `pie_BUTTON` branch (around line 159): same.
- Default opaque branch (around line 163): keep `pie_SetFogStatus(TRUE);`.
  Now that it pushes to the device, opaque world shapes get hardware fog
  back when they need it.

No new code is strictly required — Step 1 already makes those lines
effective. The only thing to add is a comment block at the top of the
function explaining that `pie_SetFogStatus` is the device-state primitive
post-Step-1, so future readers don't try to "fix" it again.

Acceptance for Step 3:

- Capture a frame: confirm `D3DRS_FOGENABLE` flips to FALSE on the first
  additive draw and back to TRUE on the next opaque shape.
- Explosions, smoke, plasma trails on the CAM_1A screenshot stop reading
  as flat yellow rectangles and show their actual sprite outlines.

### Step 4 — Keep `pie_ScreenFlip(CLEAR_FOG)` in sync

[Neuron/PieMode.cpp](Neuron/PieMode.cpp:50-55) clears the backbuffer to
`pie_GetFogColour()` when `CLEAR_FOG` is requested. After Step 1,
`pie_GetFogColour()` and `D3DRS_FOGCOLOR` are guaranteed in sync, so no
code change is needed — but verify:

- Add a `DEBUG_ASSERT` (debug-only) at the top of `pie_ScreenFlip` that
  `pie_GetFogColour() == Renderer::GetFogColor()`. If this ever fires we
  re-introduced an asymmetry.

Acceptance for Step 4:

- Screen edges (where geometry doesn't cover the cleared backbuffer) fade
  to the same colour the distant terrain fades to. No "yellow halo"
  around the rendered terrain envelope.

### Step 5 — Fix animated billboard atlas indexing (`pTexAnim`)

User confirmed the affected billboards are the animated ones, which means
the hardcoded `256` in `Neuron/Piedraw.cpp:551` is in play. After Step 3
they stop being painted yellow, but if the atlas is not 256 px wide they
sample the wrong frame and can still look wrong (single colour pulled
from an off-frame texel).

Edit [Neuron/Piedraw.cpp](Neuron/Piedraw.cpp:540-568):

- Replace `framesPerLine = 256 / poly->pTexAnim->textureWidth;` with the
  actual texture width: `framesPerLine = iV_TEXTEX(texPage)->width / poly->pTexAnim->textureWidth;`
  (the commented "should be" line on Piedraw.cpp:552 is the intended
  formula).
- The local `texPage` needs to be the current `shape->m_texpage` reaching
  this function. Trace through `pie_PiePolyFrame` /
  `pie_PiePoly` to confirm it is in scope; pass it as an argument if not.
- Guard against `iV_TEXTEX(texPage)->width == 0` or non-power-of-two
  surprises by clamping `framesPerLine` to at least 1.

Acceptance for Step 5:

- Set a breakpoint on the animated billboard branch and confirm
  `framesPerLine` matches the actual atlas dimensions for the affected
  sprite (explosion, smoke trail, plasma puff).
- Animation frames sweep through the atlas in the visible order rather
  than landing on a flat patch.

## Validation matrix

| Scenario | Expected after fix |
| --- | --- |
| Boot to title screen | No visible difference. Fog never enabled outside the 3D pass. |
| CAM_1A intro (the screenshot) | Distant ground fades to Arizona fog colour; near terrain reads as desert sand, not uniform yellow. Units and structures keep their textures. |
| `setFogColour()` from a level script | Distance fog matches the requested colour; no double-tint on near geometry. |
| Cycle debug fog colours via KeyBind (`KeyBind.cpp:466-478`) | Fog colour responds immediately each cycle; no stuck-yellow case. |
| Explosion sprite (`Effects.cpp`, additive) | Renders as a textured sprite with additive blend; no yellow box. |
| Smoke trail (`Effects.cpp`, translucent) | Renders with the right colour and the right per-frame UV offset. |
| Radar / HUD / console text | Unchanged. |
| `pie_ScreenFlip(CLEAR_FOG)` between frames | Cleared backbuffer matches the active fog colour. |

## Rollback strategy

Each step is a separate commit:

1. PieState/Renderer wiring (Step 1).
2. Lighting specular RGB clear (Step 2).
3. Piedraw comment + verification (Step 3).
4. `pie_ScreenFlip` assert (Step 4).
5. pTexAnim atlas width fix (Step 5).

Any single commit can be reverted in isolation: reverting Step 1 restores
the previous "calls do nothing" behaviour (yellow returns); reverting
Step 2 only changes the tint intensity; Steps 3–5 are local and safe to
back out.

## Build & smoke test

```powershell
msbuild InterstellarOutpost.sln /p:Configuration=Debug /p:Platform=x86
```

Then launch from the IDE, jump straight into CAM_1A, and compare against
the attached screenshot — the desert should read as desert, the four
yellow squares (build placement markers) should remain yellow (those are
correct), and the four right-hand tanks should be visibly green rather
than yellow-tinted.

## Open follow-ups (out of scope but flagged)

- `lightDoFogAndIllumination()` still does a per-vertex sqrt and full
  trig per call. Worth caching `cosA`/`sinA` once per frame later, but
  not part of this fix.
- The `Renderer::SetFog*` fallback branches we are deleting in Step 1
  imply someone expected a no-backend path. If that comes back (DX12
  stub maturing), reintroduce them as direct `rendStates` writes rather
  than re-entering `pie_SetFog*`.
- `D3DRS_SPECULARENABLE = FALSE` is now load-bearing for this design.
  Add a comment at [Neuron/D3drender.cpp:446](Neuron/D3drender.cpp#L446)
  noting that the fog path depends on it staying FALSE so a future
  cleanup doesn't flip it back.
