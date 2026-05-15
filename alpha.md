# alpha.md — Why the yellow fog is still too dense and DDS billboards still don't alpha-blend

## TL;DR

There are **two distinct bugs left**, both rooted in the same handful of
files:

1. **Hardware fog is being driven with an inverted fog factor.** The per-vertex
   specular alpha that the previous fix routed into `D3DRS_FOGENABLE` has the
   *opposite* semantics from what `lightDoFogAndIllumination()` writes today.
   The scene fades *toward* the fog colour *near* the camera and *away* from
   it far away. The 3/5 attenuation in `Lighting.cpp:617-619` softens the
   intensity globally but doesn't fix the inversion — that is why "fog is too
   dense" never goes away no matter how much that constant is reduced.

2. **The DDS alpha channel is ignored on opaque draws** because the legacy
   alpha-test render state leaks. `D3DSetTranslucencyMode()` switches
   `D3DRS_ALPHATESTENABLE` *off* the first time a translucent/additive draw
   happens, but it never switches it back on for the next opaque draw. From
   that point onward, every TRANS_DECAL submission has both alpha test **and**
   alpha blend disabled — so the alpha channel of a 32-bit ARGB DDS texture is
   simply dropped on the floor. Effects/billboards that the original engine
   used colour-keying on now render as solid quads (the "yellow box").

Both fixes are mechanical, small (≤ 30 LOC), and don't touch
`Lighting.cpp`'s math model or the IMD loader. Concrete patches at the end.

---

## 1. Where we are coming from (recap)

`fix.md` (commit `1226f56`) catalogued the two bugs and recommended **Option
A — software fog only**: keep `D3DRS_FOGENABLE = FALSE` permanently,
re-enable `D3DRS_SPECULARENABLE`, and write the fog colour into the specular
RGB so the GPU adds it on top of the diffuse.

What landed in `6d11283` / `32389a1` was effectively **Option B — hardware
fog only**, but only half-way:

- `D3DRS_SPECULARENABLE` stayed `FALSE`.
- `pie_SetFogStatus` / `pie_SetFogColour` were wired so the legacy
  cache now pushes through to `DX9Backend::SetFogEnabled/SetFogColor`
  (`Neuron/PieState.cpp:302, 328`). ✓ This is the right plumbing for
  hardware fog.
- `Lighting.cpp:625-635` was rewritten to clear `specular.rgb` to zero and
  put the depth-based fog amount into `specular.byte.a`. ✗ This is where
  the inversion bug was introduced.
- A 3/5 attenuation was added in `Lighting.cpp:617-619` as a tuning knob
  ("reduce fog alpha so the haze is less aggressive"). It is masking, not
  fixing.

The DDS-texture work landed separately (commit `c5ef254`,
"DDS included now. But alpha blending still does not work"). The
DDS loader, `pie_AddNativeTextureToTexPages`, and the
`TEXPAGE_SOURCE_DDS` branch in `Dx6TexMan.cpp` are all wired correctly —
the DDS is loaded as `D3DFMT_A8R8G8B8` with a real alpha channel
(verified by inspecting `Page-27-FX.dds`: `RGBBitCount=32`,
`ABitMask=0xFF000000`, `flags = DDS_RGB|DDS_ALPHAPIXELS`). So the alpha
data reaches the GPU. What goes wrong is the *render state* at draw time,
not the texture upload.

---

## 2. Bug 1 — Yellow fog is too dense / inverted

### 2.1 What hardware fog actually does on this codepath

The renderer submits everything (terrain, units, structures, effects) as
pre-transformed `D3D9TLVERTEX` (`Neuron/piedef.h:6-14`, FVF includes
`XYZRHW`). The fixed-function fog state in
`Neuron/DX9Backend.cpp:357-363` is:

```cpp
D3DRS_FOGTABLEMODE  = D3DFOG_NONE
D3DRS_FOGVERTEXMODE = D3DFOG_LINEAR  // ignored: vertices are pre-T&L
```

With `FOGTABLEMODE == D3DFOG_NONE` *and* pre-transformed vertices, D3D9
takes the fog factor from **per-vertex specular alpha** and applies it
using its standard blend formula
([Fog Formulas — Direct3D 9](https://learn.microsoft.com/windows/win32/direct3d9/fog-formulas)):

```
final = f * vertColor + (1 - f) * fogColor
```

where `f = specular.alpha / 255`. **`f = 1` means "fully visible vertex,
no fog";** **`f = 0` means "100% fog colour".** (Same convention as
`D3DFOG_LINEAR`: 1.0 at start, 0.0 at end. Microsoft docs confirm:
*"the fog factor typically starts at 1.0 for the near plane and decreases
to 0.0 at the far plane."*)

So the GPU expects:

| Vertex location          | Wanted specular.alpha |
|---                       | ---                   |
| Near the camera          | 255                   |
| At/past `FOG_END`        | 0                     |

### 2.2 What we actually put there

`InterstellarOutpost/Lighting.cpp:lightDoFogAndIllumination()`,
lines 552–645 (current):

```cpp
SDWORD depth = 0, fog = 0;
// ... depth is computed as a *forward* depth: 0 at camera, → 255 at FOG_END
fog = depth - (255 - umbra);   // (line 591)
if (fog < 0) fog = 0;
if (fog > 255) fog = 255;

// 3/5 attenuation (line 619)
fog = (fog * 3) / 5;

if (fog == 0) {                 // (line 621)
    *pSpecular = 0;             // ← writes specular.alpha = 0
    ...
} else {
    specular.byte.a = (uint8_t)fog;   // ← writes the forward depth
    specular.byte.r = 0;
    specular.byte.g = 0;
    specular.byte.b = 0;
    *pSpecular = specular.argb;
}
```

So the alpha that ends up in the vertex is "how *much* fog this vertex
deserves" (0 near, up to 153 far after 3/5 scale), but D3D9 reads it as
"how *much vertex* survives the fog" — exactly the opposite.

### 2.3 What that looks like on screen

For a typical Arizona fog colour (`0x00B08f5f` — the yellow-tan the user
keeps seeing) and `FOG_START=3000, FOG_RATE=40`
(`Lighting.cpp:505-506`):

| Tile distance        | `fog` raw | `fog` ×3/5 | specular.a | `f` (D3D9)  | % fog colour |
|---                   | ---       | ---        | ---        | ---         | ---          |
| At camera            | ~0        | ~0         | 0          | 0.00        | **100%**     |
| 1× FOG_RATE out      | ~0        | ~0         | 0          | 0.00        | **100%**     |
| Mid-range            | ~75       | 45         | 45         | 0.18        | 82%          |
| Far                  | 255       | 153        | 153        | 0.60        | 40%          |
| Edge / off-map tile  | n/a       | n/a        | 0          | 0.00        | **100%**     |

**The whole near-field of the map is rendered at ~100% of the fog
colour.** Foreground terrain is the most heavily fogged thing on the
screen, which is exactly the symptom. The 3/5 attenuation only changes
the high end (far tiles get *less* fog), making the gradient flatter; it
cannot rescue the inversion.

There's a related branch at `Display3d.cpp:618-622`:

```cpp
if (pie_GetFogEnabled()) {
    tileScreenInfo[i][j].light.argb    = 0xff030303;
    tileScreenInfo[i][j].specular.argb = pie_GetFogColour(); // alpha byte == 0
}
```

For *edge tiles* (off-map filler), specular.alpha = 0 (because
`pie_GetFogColour()` has `0x00` in the high byte) → `f = 0` → 100% fog.
That actually *is* the desired behaviour for off-map tiles (they should
look like the horizon haze). So this branch is correct *only because the
inversion makes it accidentally right*. Once we fix the math for regular
tiles, this branch needs to be flipped explicitly too.

### 2.4 Why "just lower FOG_START / FOG_RATE more" doesn't work

Even with `fog == 0` (i.e. the lighting code thinks no fog should apply),
the current code writes `*pSpecular = 0` (`Lighting.cpp:623`). The GPU
reads `alpha = 0` as **maximum fog**. So even with all fog flags off in
`fogStatus`, **as long as `D3DRS_FOGENABLE` is TRUE, every vertex gets
100% fog colour painted on it**. There is no way to "tune down" past
that with the current write.

Pushing `FOG_START` or `FOG_RATE` only delays the point at which a tile
moves out of the `fog == 0` zero-clamped branch — and since *both*
branches produce a fog factor of zero (`*pSpecular = 0` in the first
case, `specular.byte.a = small` in the second), the visual is identical:
yellow everywhere.

### 2.5 Recommended fix (smallest patch)

Two-line invert. Stop applying a global attenuation that no longer means
anything.

```cpp
// InterstellarOutpost/Lighting.cpp

// (Drop the 3/5 hardware-fog scaling — it was a workaround for the
//  inversion, not a real tuning knob. Re-introduce a *real* tuning knob
//  in fog density by widening FOG_START/FOG_RATE instead.)

if (fog == 0)
{
    // Vertex is in front of FOG_START → fully visible → alpha = 255
    PIELIGHT s = {};
    s.byte.a = 0xFF;
    *pSpecular = s.argb;
    lighting.byte.a = UBYTE_MAX;
    lighting.byte.r = brightness;
    lighting.byte.g = brightness;
    lighting.byte.b = brightness;
}
else
{
    // Convert "amount of fog" → "amount of vertex visible"
    specular.byte.a = static_cast<uint8_t>(255 - fog);
    specular.byte.r = 0;
    specular.byte.g = 0;
    specular.byte.b = 0;
    *pSpecular = specular.argb;
    lighting.byte.a = UBYTE_MAX;
    lighting.byte.r = brightness;
    lighting.byte.g = brightness;
    lighting.byte.b = brightness;
}
```

And in `InterstellarOutpost/Display3d.cpp:621`, the edge-tile branch
should now write `specular.alpha = 0` *explicitly*, because that's no
longer accidentally what `pie_GetFogColour()` produces — keep the RGB if
you also fix the alpha to 0:

```cpp
if (pie_GetFogEnabled())
{
    tileScreenInfo[i][j].light.argb    = 0xff030303;
    tileScreenInfo[i][j].specular.argb = pie_GetFogColour() & 0x00FFFFFF;
    // (high byte is already 0 in practice, but be explicit so it survives
    //  any future change to pie_SetFogColour that decides to pack the
    //  alpha differently.)
}
```

After this:

| Vertex                | new specular.a | `f`  | % fog colour |
|---                    | ---            | ---  | ---          |
| Near                  | 255            | 1.00 | 0%           |
| Mid (`fog`=75)        | 180            | 0.71 | 29%          |
| Far (`fog`=255)       | 0              | 0.00 | 100%         |
| Edge tile             | 0              | 0.00 | 100%         |

That is what fog is supposed to look like.

### 2.6 Why not just turn hardware fog off (Option A from fix.md)?

It is also a valid fix and produces less risk *if* you are willing to
also re-enable `D3DRS_SPECULARENABLE` and put the fog colour back into
`specular.rgb` so the original software-fog math works. The current code
does neither — it has the *plumbing* for hardware fog (real device
state, real per-vertex factor) but the *math* of software fog (forward
depth, RGB zeroed). Pick a lane.

I am recommending the hardware-fog lane (this section) because:

- The plumbing change in `PieState.cpp:302/328` and the deletion of the
  software-fog brightness fade in `Lighting.cpp:626-630` already
  happened. Reverting them is more code churn than just inverting the
  alpha.
- Hardware fog is free on the GPU and runs after texturing, so it tints
  textured pixels *and* edge clears uniformly — which is what the
  level-script `setFogColour` callers expect.
- `D3DRS_SPECULARENABLE = TRUE` was disabled for a documented reason
  (commit `83e8ff0`: *"the game's software fog via specular doesn't work
  correctly with DX9"*). Turning it back on is a regression risk that
  the inversion fix avoids.

---

## 3. Bug 2 — DDS alpha is ignored on opaque (and on the *next* opaque) draws

### 3.1 What the user sees

Effects whose source texture is a 32-bit ARGB DDS (e.g. `Page-27-FX.dds`)
appear as flat, opaque quads. The texture's transparent texels are not
discarded and not blended; instead, the diffuse colour fills the entire
polygon. With current fog state (Bug 1), the "fill" colour is the fog
colour — so the user gets a yellow rectangle where a soft, alpha-keyed
sprite should appear.

This persists even though `Data.cpp:58` loads the DDS via
`DirectX::CreateDDSTextureFromMemory()` and
`Tex.cpp:124-129` correctly stores
`TEXPAGE_SOURCE_DDS` + `pNativeTexture`. The bug is downstream of the
upload, not in it.

### 3.2 The alpha-test render-state leak

Two snippets, in two files, together produce the bug.

`Neuron/DX9Backend.cpp:351-354` (`SetDefaultRenderStates`) — every device
init:

```cpp
m_pDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
m_pDevice->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
m_pDevice->SetRenderState(D3DRS_ALPHAFUNC, D3DCMP_NOTEQUAL);
m_pDevice->SetRenderState(D3DRS_ALPHAREF, 0x00000000);
```

Then `D3DReInit` (`Neuron/D3drender.cpp:212-216`) flips alpha test on:

```cpp
DX9Backend* backend = Renderer::GetDX9Backend();
if (backend != nullptr)
    backend->SetLegacyColorKeying(true, g_sD3Dinfo.bAlphaKey == TRUE);
// → DX9Backend::SetLegacyColorKeying(true, true)
// → D3DRS_ALPHATESTENABLE = TRUE   (DX9Backend.cpp:1300)
```

`g_sD3Dinfo.bAlphaKey` is hard-set to `TRUE` in
`Screen.cpp:187`. So out of the box, alpha test = `NOTEQUAL` against
`ALPHAREF = 0` — discard fragments whose alpha is exactly 0. Good for
PCX colour-keying, good enough for DDS with binary alpha.

Now `Neuron/D3drender.cpp:117-178` (`D3DSetTranslucencyMode`):

```cpp
pDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, row.blendEnable);

// Blended passes should not inherit alpha-test from color-keyed opaque passes,
// or low non-zero border alpha can show a visible quad around effects.
if (row.blendEnable)
{
    pDevice->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
}
```

The `if (row.blendEnable)` branch fires for `TRANS_ALPHA`,
`TRANS_ADDITIVE`, `TRANS_FILTER`. It is **one-way**: it switches alpha
test off on the way into a translucent/additive draw, but it never
switches alpha test back on when returning to `TRANS_DECAL`.

Sequence of events in a normal frame:

1. Terrain pass → `TRANS_DECAL` (no change to alpha test, still TRUE).
2. First explosion → `TRANS_ADDITIVE` → alpha test OFF.
3. Next opaque draw → `TRANS_DECAL` → no change to alpha test
   (stays OFF).
4. Every subsequent opaque draw for the rest of the frame, and the rest
   of the session, runs with alpha test OFF.

For a DDS texture page whose alpha channel encodes the visible outline of
a billboard sprite, the consequences for the *opaque* draw are:

| Alpha in texture | Alpha test (off) | Alpha blend (off) | What you see           |
|---               | ---              | ---               | ---                    |
| 0   (transparent)| not discarded    | drawn as opaque   | filled with diffuse RGB|
| 1..254 (soft)    | not discarded    | drawn as opaque   | filled with diffuse RGB|
| 255 (opaque)     | not discarded    | drawn as opaque   | correct                |

So you see the **whole polygon quad** instead of the sprite shape. With
fog tinting that quad yellow (Bug 1), it is a yellow box. Even after
Bug 1 is fixed, the same opaque billboard will be a black/white/grey
box — the alpha test leak is independent.

### 3.3 The colour-key threshold is wrong for DDS alpha

A separate, smaller issue. With

```cpp
D3DRS_ALPHAFUNC = D3DCMP_NOTEQUAL
D3DRS_ALPHAREF  = 0x00000000
```

only texels with alpha *exactly* 0 are discarded. For PCX → palette index
0 (always exactly 0 alpha after `dtm_LoadTextureData`'s colour-key
branch, `Dx6TexMan.cpp:293-297`) this was fine. For DDS, anti-aliased
edges have alphas in the 1..254 range — they pass the test and render
*opaque* with their full diffuse colour. The visual signature is a
single-pixel hard fringe around DDS sprites where the soft alpha edge
should have been.

The standard fix is to compare against a real threshold:

```cpp
D3DRS_ALPHAFUNC = D3DCMP_GREATEREQUAL
D3DRS_ALPHAREF  = 0x00000080   // 128 — typical cutout midpoint
```

This is still binary discard (no blending), but it lets DDS authors get
the same "alpha < 128 means transparent" behaviour they would use in any
modern tool. For draws that *want* soft alpha (smoke, fire), they go
through `TRANS_ALPHA` / `TRANS_ADDITIVE` anyway, where alpha test is off
and the alpha channel drives `SRCALPHA, INVSRCALPHA` blending — that
path already works for DDS once Bug 1 is gone.

### 3.4 Recommended fixes for Bug 2

**Fix 2a (essential): make `D3DSetTranslucencyMode` set alpha test
symmetrically.** Don't leak the off state into TRANS_DECAL.

```cpp
// Neuron/D3drender.cpp:163-170

pDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, row.blendEnable);

// Alpha test follows the inverse of alpha blend in this codebase:
//   - opaque (TRANS_DECAL): alpha-test ON  (colour-key / DDS cutout)
//   - blended (TRANS_ALPHA/ADDITIVE/FILTER): alpha-test OFF
// Keep both directions explicit so the state doesn't leak between draws.
pDevice->SetRenderState(D3DRS_ALPHATESTENABLE,
                        row.blendEnable ? FALSE : TRUE);
```

**Fix 2b (recommended for DDS aesthetics): bump the alpha-test
reference up.** Edit `DX9Backend::SetDefaultRenderStates`
(`Neuron/DX9Backend.cpp:353-354`):

```cpp
m_pDevice->SetRenderState(D3DRS_ALPHAFUNC, D3DCMP_GREATEREQUAL);
m_pDevice->SetRenderState(D3DRS_ALPHAREF,  0x00000080);  // 128
```

(`D3DCMP_NOTEQUAL` + `ALPHAREF=0` is mathematically equivalent to
`D3DCMP_GREATER` + `ALPHAREF=0`; switching to `>= 128` is the change
that matters for DDS soft edges.)

**Fix 2c (defensive): force the alpha-test state at pass-entry for the
3D scene.** Belt-and-braces in case some new code path forgets to call
`D3DSetTranslucencyMode`. Add to the start of the 3D pass in
`InterstellarOutpost/Display3d.cpp` (near the existing
`Renderer::SetFogEnabled(TRUE)` at line 395 / the equivalent block that
wraps the world draw):

```cpp
// Re-arm alpha-test for opaque world geometry. D3DSetTranslucencyMode
// turns it off for blended passes but doesn't restore it.
if (auto* be = Renderer::GetDX9Backend())
    be->SetLegacyColorKeying(true, true);
```

With 2a in place, 2c is strictly redundant, but it is one line and it
fingerprints the invariant in the file that *cares* about it.

### 3.5 Things that are NOT the problem (so don't touch them)

- The DDS upload path. `CreateDDSTextureFromMemory` in
  `DDSTextureLoader.cpp` correctly returns `D3DFMT_A8R8G8B8` for the
  32-bit ARGB DDS files in `Assets/Texpages/`. The texture's alpha
  channel reaches the GPU intact.
- The texture stage state. For `TRANS_ALPHA` the stage is
  `ALPHAOP = MODULATE(TEXTURE, DIFFUSE)`; for `TRANS_ADDITIVE` it is
  `ALPHAOP = SELECTARG1(TEXTURE)`. Both correctly source from texture
  alpha — so once alpha *blend* is enabled, DDS billboards already
  blend correctly. The bug is in the *opaque* path losing alpha *test*,
  not in any blended path losing alpha blend.
- `pie_AddNativeTextureToTexPages` / `texInitPage`. These intentionally
  set `bColourKeyed = FALSE` for DDS (`Tex.cpp:124`) because DDS uses a
  real alpha channel and does not need palette-index-0 colour-keying.
- The `PIE_COLOURKEYED` poly flag in IMD files. It still affects the
  bilinear filter toggle in `Piedraw.cpp:518-523` and is harmless.
- `D3DRS_SPECULARENABLE = FALSE`. Leave it alone — see §2.6.

---

## 4. Concrete patch summary

Six edits, three files. Build x86 Debug, boot to a campaign mission with
fog enabled, watch for:

- No more yellow tint on near terrain. Fog should *increase* with
  distance, not the other way around.
- Effects (`Effects.cpp` smoke/blood/plasma/firework) should render with
  visible texture content, not flat coloured rectangles.
- The 2D HUD should be unaffected (it already is).

| # | File | Lines | Change |
|---|---|---|---|
| 1 | `InterstellarOutpost/Lighting.cpp` | 617-619 | Delete the 3/5 fog-alpha attenuation block. |
| 2 | `InterstellarOutpost/Lighting.cpp` | 621-628 | When `fog == 0`, write `specular.argb = 0xFF000000` (alpha=255 = no fog), not `0`. |
| 3 | `InterstellarOutpost/Lighting.cpp` | 631 | `specular.byte.a = 255 - fog;` (was `fog`). |
| 4 | `InterstellarOutpost/Display3d.cpp` | 621 | Mask high byte to zero explicitly: `pie_GetFogColour() & 0x00FFFFFF`. |
| 5 | `Neuron/D3drender.cpp` | 167-170 | Make the alpha-test toggle symmetric: `FALSE` for blended, `TRUE` for `TRANS_DECAL`. |
| 6 | `Neuron/DX9Backend.cpp` | 353-354 | Switch alpha test to `GREATEREQUAL`/`128` (only matters for DDS soft edges; harmless for PCX). |

Optional defensive add (Fix 2c) in `Display3d.cpp` near the 3D pass
re-arm point: one line forcing `SetLegacyColorKeying(true, true)`.

Diff-sized: ~25 lines added, ~10 removed. No new files, no API changes,
no behaviour changes for any code that does not load a DDS texture.

---

## 5. Things to confirm before merging

1. **Is `D3DRS_FOGCOLOR` currently being set per-mission?** Run with the
   fog-cycle debug key (`Ctrl+L`, `KeyBind.cpp:458-482`) and confirm the
   per-cycle colour actually shows up after fog inversion is fixed.
   If the cycle has *no* visible effect post-fix, `Renderer::SetFogColor`
   in `Neuron/Renderer.cpp:191-205` may still be short-circuiting (note
   the `if (pie_GetFogColour() != color) { pie_SetFogColour(color);
   return; }` early-out is suspicious — it never reaches the backend
   write on first set; it relies on `pie_SetFogColour` to re-enter
   `Renderer::SetFogColor` via `PieState.cpp:328`, which works but is a
   re-entrancy that's easy to break).

2. **`D3DRS_SPECULARENABLE = FALSE` regression?** Commit `83e8ff0`
   mentioned a bug with specular. The fix here does *not* re-enable
   specular, so that regression stays fixed. If a future change wants
   software fog, that conversation needs the commit-`83e8ff0` author to
   weigh in on what broke.

3. **Are any DDS billboards drawn `pie_Draw3DShape(... 0, 0)` (i.e.
   opaque)?** A quick grep over `Effects.cpp` says yes — `renderWaypointEffect`
   (`Effects.cpp:1329`) draws an effect with flags `= 0`, and
   `renderGravitonEffect` (`Effects.cpp:1534`) likewise. With Fix 2a in
   place, these will now respect the DDS alpha cut-out. Visually verify
   they don't suddenly become invisible — if the DDS file has all-zero
   alpha for a sprite that *should* render opaque, the texture is
   wrong (not the renderer).

4. **The bucket sorter.** `Bucket3d.cpp` already buckets translucent vs
   opaque draws; nothing in this fix changes that. If, after the fix,
   billboards show through walls, that is a separate Z-sort issue, not
   an alpha issue.
