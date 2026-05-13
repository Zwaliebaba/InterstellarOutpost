# Fix: Yellow fog over the 3D scene and yellow-boxed billboards

## TL;DR

There are **two parallel fog implementations** in the codebase that are now in
conflict, and one of them is silently active and tinting the 3D scene. The
"yellow boxes" the user sees in place of billboards are the same fog tint being
slammed on top of every TLVERTEX draw — including transparent/cutout sprites —
because the per-vertex fog factor is non-zero even when the higher-level code
believes it has switched fog off.

The fix has two parts:

1. Make `pie_SetFogStatus()` / `pie_SetFogColour()` actually push state through
   to the device, so that the high-level "turn fog off for this draw call"
   calls scattered throughout `Piedraw.cpp` and `Display3d.cpp` do something.
2. Keep the per-vertex specular fog factor out of effect (billboard) vertices
   by clearing specular alpha on those vertices, and stop driving the
   per-vertex specular RGB with the fog colour now that `D3DRS_SPECULARENABLE`
   is permanently off.

Once both are applied, the yellow tint disappears from the 3D scene and
billboards render with their real textures instead of a flat coloured quad.

---

## 1. Architecture recap (just the parts that matter)

The renderer is fixed-function D3D9. The active backend is `DX9Backend` chosen
in `Neuron/Renderer.cpp:42-72` (DX12 is requested first but falls back
immediately because it is a stub).

All in-world geometry — terrain, units, buildings, effects (billboards) — is
submitted as pre-transformed `D3D9TLVERTEX` (FVF =
`XYZRHW | DIFFUSE | SPECULAR | TEX1`, declared in `Neuron/piedef.h:6-14`).
That FVF flag combination is important because:

* For pre-transformed vertices, the fixed-function pipeline cannot use the
  Z-based fog table. With `D3DRS_FOGTABLEMODE = D3DFOG_NONE` (set in
  `Neuron/D3drender.cpp:479`), D3D9 takes the fog factor from the **alpha
  component of the per-vertex specular colour**.
* `D3DRS_SPECULARENABLE` only controls whether specular **RGB** is added to
  diffuse output. It does **not** turn off the alpha-as-fog-factor behaviour.

So with `D3DRS_FOGENABLE = TRUE` and any vertex that has non-zero specular
alpha, hardware fog tints the pixel toward `D3DRS_FOGCOLOR`.

There are two redundant state caches that drive this:

| Layer | API | What it actually touches |
| --- | --- | --- |
| Legacy "PIE" | `pie_SetFogStatus`, `pie_SetFogColour`, `pie_EnableFog` | Only the `rendStates` struct in `Neuron/PieState.cpp`. Never calls the device. |
| New Renderer | `Renderer::SetFogEnabled`, `Renderer::SetFogColor` | Calls into `DX9Backend::SetFogEnabled` / `SetFogColor` → `D3DRS_FOGENABLE` / `D3DRS_FOGCOLOR`. |

Per-vertex specular RGB/alpha is computed by
`lightDoFogAndIllumination()` in `InterstellarOutpost/Lighting.cpp:552-642`
using the **PIE** fog colour (`pie_GetFogColour()`), independently of whatever
is on the device.

That asymmetry is the root of both bugs.

---

## 2. Bug 1 — Yellow fog over the entire 3D landscape

### What the user sees
A uniform yellow / tan haze over terrain, units, structures. The 2D HUD
(radar, console messages, widgets) is unaffected.

### Why only 3D is tinted
`Renderer::SetFogEnabled(FALSE)` **is** called wrapped around every 2D pass
(`InterstellarOutpost/Display3d.cpp:386, 402, 407`, `Arrow.cpp:38`,
`Component.cpp:245`, `Console.cpp:354`, `IntDisplay.cpp:655`, etc.) — these go
through the new Renderer API and therefore actually clear `D3DRS_FOGENABLE` on
the device. So the 2D overlay is rendered with fog hardware-disabled and looks
correct.

Inside the 3D pass the fog enable is **not** cleared anywhere. The Piedraw
code that intends to disable fog for additive/translucent shapes calls
`pie_SetFogStatus(FALSE)` (`Neuron/Piedraw.cpp:134, 147, 159, 163`) but that
function only mutates `rendStates.fog` (`Neuron/PieState.cpp:281-295`) — it
never reaches the device.

Net result for the 3D pass:

* `D3DRS_FOGENABLE = TRUE` (last set to TRUE by `Renderer::SetFogEnabled(TRUE)`
  in `Loop.cpp:500` or `Display3d.cpp:395` and never reset).
* `D3DRS_FOGCOLOR` is whatever was last set on the device — either 0 from
  init, the loaded saved-game value (`Game.cpp:1522`, `3029`), the level
  script's `setFogColour()` (`ScriptFuncs.cpp:2828`), or a key-bound debug
  cycle value from `KeyBind.cpp:466-478` (`0x00c9920f` "Urban" is a strong
  yellow-orange and is the first entry of that cycle).
* Per-vertex specular alpha = `fog` from `lightDoFogAndIllumination`
  (`Lighting.cpp:627`) — non-zero for any tile beyond `FOG_START`.

So the GPU lerps every terrain/unit pixel toward `D3DRS_FOGCOLOR` by an amount
proportional to camera distance. If `D3DRS_FOGCOLOR` has been touched at all
since startup with anything yellow-leaning (the Urban debug colour, or a
campaign-1 level script), the entire 3D scene drowns in it.

### Why the recent "disable specular" change did not help
`Neuron/D3drender.cpp:446` was changed to
`pDevice->SetRenderState(D3DRS_SPECULARENABLE, FALSE);` with the comment
*"Disable specular - the game's software fog via specular doesn't work
correctly with DX9"*. That stops the **specular RGB** from being added to
diffuse output, but the **specular alpha** is still consumed by hardware fog.
The original `lightDoFogAndIllumination` algorithm was a software-fog scheme
that wanted the specular RGB *added* (i.e. SPECULARENABLE=TRUE) and the
hardware fog **off**. The current state is the opposite of both.

### Fix

There are two acceptable end states. Pick one — I recommend **A** because it
keeps the existing per-vertex computation working and avoids fighting a path
that the rest of the code already relies on.

#### Option A (recommended) — Use only the legacy software fog path

* Re-enable specular addition: `D3DRS_SPECULARENABLE = TRUE`.
* Permanently disable hardware fog: `D3DRS_FOGENABLE = FALSE`, and remove the
  paths that switch it back on.
* Make `pie_SetFogStatus` push to the device anyway, so callers in Piedraw
  that disable fog for additive shapes actually take effect on the
  software-fog path. With software fog the "disable" is achieved by zeroing
  specular per-vertex, which the additive/translucent branches in
  `Piedraw.cpp:142,152` already do (`specular.argb = 0;`).

Concrete edits:

```cpp
// Neuron/D3drender.cpp:446 — revert
pDevice->SetRenderState(D3DRS_SPECULARENABLE, TRUE);
```

```cpp
// Neuron/D3drender.cpp:476 — keep
pDevice->SetRenderState(D3DRS_FOGENABLE, FALSE);
```

```cpp
// Neuron/Renderer.cpp:253-264 — make this a no-op on the device or remove
// all callers that toggle hardware fog. Leave the s_fogEnabled flag for
// IsFogEnabled() readers, but do NOT call backend->SetFogEnabled.
void SetFogEnabled(BOOL enable)
{
    s_fogEnabled = (enable != FALSE);
    // Hardware fog stays off; software fog is driven per-vertex via
    // specular RGB+alpha set up in lightDoFogAndIllumination().
}
```

```cpp
// InterstellarOutpost/Loop.cpp:500 — remove this call; it currently re-arms
// hardware fog at the end of every frame.
// Renderer::SetFogEnabled(TRUE);
```

```cpp
// InterstellarOutpost/Display3d.cpp:395 — same: remove or leave the
// SetFogEnabled but make it a no-op as above.
```

#### Option B — Use only hardware fog

If you would rather rely on D3D fog and retire `lightDoFogAndIllumination`'s
specular trickery:

* Keep `D3DRS_SPECULARENABLE = FALSE` (current).
* In `Lighting.cpp:625-631`, stop writing the fog **RGB** into specular. Keep
  only the alpha (fog factor). The hardware will combine the alpha with
  `D3DRS_FOGCOLOR` itself.
* Make `pie_SetFogColour` push the colour onto the device. Either rewrite
  `Neuron/PieState.cpp:299-318` to call `Renderer::SetFogColor(colour);` after
  caching, or enable the `#define pie_SetFogColour(c) Renderer::SetFogColor(c)`
  redirection that already exists (commented out) in
  `Neuron/RenderCompat.h:51`. Same for `pie_SetFogStatus` →
  `Renderer::SetFogEnabled`.
* Make `pie_SetFogStatus(FALSE)` actually disable fog on the device, so the
  callers in `Piedraw.cpp:134,147,159` work for additive/translucent draws.

Either option fixes the yellow tint. Option A is mechanically smaller and
keeps the existing `Lighting.cpp` math, which is also used by edge tiles
(`Display3d.cpp:618-622`).

---

## 3. Bug 2 — Billboards rendered as yellow boxes

### What the user sees
Effects/particles (explosions, smoke, blood, plasma, steam, firework — all
the `pie_Draw3DShape(... pie_ADDITIVE/pie_TRANSLUCENT ...)` calls in
`Effects.cpp:1329-1651`) appear as flat yellow quads instead of the textured
sprites.

### Why
Same root cause, slightly different symptom path:

1. `pie_Draw3DShape` for `pie_ADDITIVE` / `pie_TRANSLUCENT` calls
   `pie_SetFogStatus(FALSE)` (`Piedraw.cpp:134, 147`). As established above,
   this **does nothing on the device**: `D3DRS_FOGENABLE` stays TRUE.
2. The same function sets `specular.argb = 0` for additive/translucent
   (`Piedraw.cpp:142, 152`). That means per-vertex specular alpha = 0, so a
   well-behaved GPU should apply zero fog to this draw.
3. **However**, the vertex data is emitted via `D3DDrawPoly` /
   `D3D_PIEPolygon` (`D3drender.cpp:109-171`) which doesn't change any state
   between calls. Whatever specular alpha lingered in the previous TLVERTEX
   write-up path is **not** what the GPU consumes — D3D reads per-vertex from
   the buffer directly, so this isn't the leak.
4. The actual leak: `BlendMode::Additive` uses
   `srcBlend = ONE, destBlend = ONE` (`D3drender.cpp:271-283`). Hardware fog
   runs **after** the pixel shader and **before** the blend, so the fog
   contribution becomes part of the source colour that gets added to the
   framebuffer. With `D3DRS_FOGENABLE = TRUE` and any TLVERTEX whose specular
   alpha is *not* exactly 0, the source colour is replaced by a lerp toward
   `D3DRS_FOGCOLOR`. In the additive path this is harmless only if specular
   alpha is exactly 0; the code believes it is, but…
5. Look at how the buffer is populated in `Piedraw.cpp:254-255`:
   ```cpp
   pieVrts[n].light.argb    = colour.argb;
   pieVrts[n].specular.argb = specular.argb;   // <-- 0 for additive
   ```
   This part is fine. But for **billboards animated through `pTexAnim`**
   (`Piedraw.cpp:540-568`) the UVs are adjusted but the specular is taken
   from `colour/specular` set above the polygon loop — still 0 for additive.
   Also fine.

   The bug appears with **non-additive textured polys**: the same
   `pie_DrawPoly` path that draws terrain is also used by ground decals /
   ground-attached billboards (`Bucket3d.cpp` schedules them, the draw goes
   through `pie_Draw3DShape` → `pie_PiePolyFrame` → `pie_PiePoly` →
   `D3D_PIEPolygon`). For those, `specular.alpha` is the fog amount, and the
   hardware fog tints them toward `D3DRS_FOGCOLOR`. With the colour-key alpha
   test (`D3drender.cpp:448-453`,
   `D3DRS_ALPHAFUNC = D3DCMP_NOTEQUAL, D3DRS_ALPHAREF = 0`), the texture's
   *transparent* texels (palette index 0) are discarded — but the fog
   contribution is still added on top of the kept texels.

   In short: when fog is on, a sprite that should be e.g. a smoke puff has
   the smoke pixels added on top of a fog-coloured base. With strong fog
   factor and a saturated `D3DRS_FOGCOLOR`, the smoke colour is washed out
   and what reads as "the billboard quad" becomes a solid yellow rectangle
   bounded by the polygon outline rather than the sprite outline. That is
   exactly the "yellow box" symptom.

6. Secondary contributor: `pie_ScreenFlip(CLEAR_FOG)`
   (`Neuron/PieMode.cpp:50-55`) clears the backbuffer to `pie_GetFogColour()`.
   For tile edges and any pixel where depth-fail/alpha-test discards the
   geometry, the cleared yellow colour shines through unchanged. This
   makes "yellow box" the dominant visual even where the sprite would
   otherwise be transparent.

### Fix

The same fix from §2 resolves this. Once hardware fog is no longer enabled
during the 3D pass (Option A) or the per-vertex specular alpha is the only
fog input and additive/translucent draws zero it (which they already do
under Option B once `pie_SetFogStatus(FALSE)` actually disables the device
fog around those draws), billboards render their real textures again.

If you adopt Option A, also clean up `lightDoFogAndIllumination` so it
doesn't write the fog tint into specular for sprite draw paths — but the
existing `specular.argb = 0` guards in `pie_Draw3DShape` already cover the
common case.

If you adopt Option B, **bracket the additive/translucent draws** explicitly:

```cpp
// Neuron/Piedraw.cpp  — pie_Draw3DShape, around the existing block:
if (pieFlag & pie_ADDITIVE)
{
    Renderer::SetFogEnabled(FALSE);          // actually disable device fog
    pie_SetBlendMode(BlendMode::Additive);
    // ... existing alpha math ...
    specular.argb = 0;
    pie_SetBilinear(TRUE);
}
else if (pieFlag & pie_TRANSLUCENT)
{
    Renderer::SetFogEnabled(FALSE);
    pie_SetBlendMode(BlendMode::Alpha);
    // ... existing alpha math ...
    specular.argb = 0;
    pie_SetBilinear(FALSE);
}
else
{
    if (pieFlag & pie_BUTTON)
    {
        Renderer::SetFogEnabled(FALSE);
        pie_SetDepthBufferStatus(DEPTH_CMP_LEQ_WRT_ON);
    }
    else
    {
        Renderer::SetFogEnabled(TRUE);       // restore for opaque world geometry
    }
    pie_SetBlendMode(BlendMode::Opaque);
    // ... existing bilinear logic ...
}
```

…and remove the now-meaningless `pie_SetFogStatus(...)` calls in
`Piedraw.cpp:134, 147, 159, 163` (or, better, redefine `pie_SetFogStatus` to
forward to `Renderer::SetFogEnabled` and leave the existing call sites
unchanged — see the commented `RenderCompat.h:50-55` macros).

### Don't forget the clear colour

`pie_ScreenFlip(CLEAR_FOG)` will keep painting the backbuffer with the
software-fog state colour. If you go with Option A this is fine — the cleared
edges of the screen are *supposed* to fade to the fog colour, and that fog
colour is what `pie_SetFogColour` already controls. If you go with Option B,
make sure `pie_SetFogColour` and `Renderer::SetFogColor` are kept in sync
(easiest: make the legacy function forward to the new one, as already
prepared via the commented macros in `RenderCompat.h:51`).

---

## 4. Concrete patch summary (Option A — recommended)

Files to edit:

| File | Change |
| --- | --- |
| `Neuron/D3drender.cpp:446` | `D3DRS_SPECULARENABLE = TRUE` (revert) |
| `Neuron/D3drender.cpp:476-482` | Keep `D3DRS_FOGENABLE = FALSE`, drop the table/vertex-mode setup (irrelevant when hardware fog is off) |
| `Neuron/Renderer.cpp:253-264` | Stop forwarding `SetFogEnabled` to the backend; only update `s_fogEnabled` |
| `Neuron/Renderer.cpp:266-277` | Keep `SetFogColor` forwarding to `pie_SetFogColour` (state-only) — drop the device write |
| `InterstellarOutpost/Loop.cpp:500` | Remove `Renderer::SetFogEnabled(TRUE);` |
| `InterstellarOutpost/Display3d.cpp:386, 395, 402, 407` | Remove (no longer meaningful) — or leave; they'll be no-ops |

After these edits:

* `D3DRS_FOGENABLE` is `FALSE` for the whole session. The GPU never blends
  toward `D3DRS_FOGCOLOR`.
* `lightDoFogAndIllumination` continues to compute per-vertex specular as
  before, and with `D3DRS_SPECULARENABLE = TRUE` the GPU adds specular RGB
  onto the diffuse output — recovering the original "software fog" look.
* Additive/translucent effects already zero `specular.argb` before
  submission, so they get no fog tint. Billboards render their textures.
* 2D overlay code keeps calling `Renderer::SetFogEnabled(FALSE)`; that is
  now a no-op on the device and doesn't matter — the 2D draws use
  vertices whose specular is 0 (`pie_DrawImage` sets
  `style->specular.argb = 0x00000000` at `Piedraw.cpp:290`), so no
  specular RGB is added on top of UI elements.

---

## 5. Things I want to confirm before merging

I do not have a running build to validate this against, and a few corner
cases hinge on assumptions I would like to verify with the user before
landing the patch:

1. **What is `D3DRS_FOGCOLOR` at the moment the user sees the bug?**
   Is the user inside a campaign mission whose script calls `setFogColour`,
   on a multiplayer skirmish, or in the title/menu? The shade of yellow
   would tell us whether it's the Urban debug colour (`0x00c9920f`),
   the Arizona script default (`0x00B08f5f`), or something a level
   script set. If a screenshot is available, that would be ideal.

2. **Is `D3DRS_SPECULARENABLE = FALSE` intentional, or a debug artifact?**
   Commit `83e8ff0` introduced it with the comment "software fog via specular
   doesn't work correctly with DX9". Do you remember *what* didn't work — was
   it the colour being doubled, or specular highlights showing on units, or
   something else? Knowing that determines whether Option A is even
   acceptable.

3. **Are there any custom shaders or post-process stages?** I did not find
   any (`*.hlsl`, `*.fx`), and `D3DDrawPoly` uses `SetFVF(D3D9_FVF_TLVERTEX)`
   exclusively, but please confirm. Option A is only safe if rendering
   really is pure fixed-function.

4. **Billboards: which IMDs are showing as yellow?** If it's specifically
   the animated `pTexAnim` ones, there is a secondary issue I noticed worth
   following up on but not part of this fix:
   `Piedraw.cpp:551` hardcodes `framesPerLine = 256 / pTexAnim->textureWidth`
   while `Dx6TexMan.cpp` now keeps textures at their natural (non-256)
   dimensions after the recent
   `D3DXCreateTexture` → `pDevice->CreateTexture` switch. If any sprite
   atlas is not 256 pixels wide the frame offset will be wrong. That would
   produce a wrong-area-of-the-atlas sample, which on a sparse atlas can
   read as a single flat colour. I'd want to know the atlas dimensions for
   the affected billboards before claiming this is or isn't a contributor.

If you can answer (1), (2) and (4) we can lock in Option A vs Option B and
ship the patch with confidence. (3) is a sanity check only.
