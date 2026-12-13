# ADR-025 — Full colour and alpha in sprites

*Written as ADR-022; renumbered the same day, because the universe store (ADR-022) had taken that number first.*

**Status:** accepted, 2026-12-13; its "any colour" is superseded the same day by [ADR-027](ADR-027-vga-palette.md) (VGA's default 256 colours), while its alpha stands. Accepted on the owner's decision that day to drop the Apollo palette for any 8-bit RGBA colour, alpha included. Amends ADR-001 (what the bake accepts and how it composites), ADR-002 (no blending) and ADR-018 (alpha is 0 or 1).

## Context

Until now every sprite pixel had to be one of Apollo's 46 colours and fully opaque or fully transparent (`Design.md`, "Palette" and "Opacity"). The bake enforced both rules, and the renderer relied on the second: with no translucent texels it drew sprites without blending and discarded the transparent ones. The owner wants any colour from 0 to 255 per channel, with alpha.

Most of the path already carried full colour:

- the textures are uncompressed `B8G8R8A8_UNORM` (ADR-001);
- sprites are read with `Load`, one texel per pixel and no filtering (ADR-002);
- they are drawn back to front in the CPU's order with no depth buffer, which is the order blending needs;
- the sprite shader already returned the texel's alpha, recolour included.

## Decision

- **Any 8-bit RGBA colour.** The bake no longer checks colours against a palette. Apollo remains what the existing art is drawn in, and a sensible palette to keep drawing from, but it is not a rule.
- **The bake composites with alpha, as Aseprite does.** `Tools/BakeSprites.py` blends each visible pixel with Aseprite's normal blend (`rgba_blender_normal`, in its integer arithmetic). The opacity is the pixel's alpha, times the cel's opacity, times the layer's. The result is stored with straight alpha.
  - Runs of fully opaque pixels at full opacity are still copied, so opaque art bakes exactly as before.
  - Frames are trimmed to their visible pixels: alpha above 0.
- **Still refused:** blend modes other than normal, and a group's own opacity when the file says groups composite on their own first (header flag 2). Without that flag Aseprite ignores a group's opacity, and so does the bake. Either refused case would need each group composited separately; giving the layers the opacity says the same thing.
- **The renderer blends by straight alpha.** The sprite pipeline uses the overlay's blend: colour `SRC_ALPHA, INV_SRC_ALPHA`. The target's alpha now blends `ONE, INV_SRC_ALPHA` in both pipelines, so a frame cleared opaque stays opaque, and the upscale pass (ADR-009) still shrinks an opaque image. Texels at alpha 0 are still discarded.
- **Faction recolour is unchanged.** The swap still matches the four hull steps `#394a50` `#819796` `#a8b5b2` `#c7cfcc` exactly (ADR-018). Alpha passes through it.
  - Those four colours are **reserved for hulls**: any other art that uses one of them is recoloured with the ship.
  - A translucent pixel recolours if its colour is exactly a step.

## Measured

- **The existing art is unchanged.** I baked every sprite in `Art/` with the new tool into a temporary folder and compared the files with `diff -rq` against the old tool's output in `x64/Sprites`. All 81 DDS and JSON pairs are byte-identical. The only differences are stale files of three ships deleted earlier.
- **Translucent compositing matches Aseprite exactly.** The test sprite was 24 × 16 with a `BG` layer and four drawn layers:
  - semi-transparent pixels;
  - a layer at opacity 140 with a cel at opacity 200;
  - two layers in a group, one at opacity 210.

  I made it in Aseprite 1.3 and compared Aseprite's composite (`Image:drawSprite`, `BG` hidden) with `composite_frame`. All 384 pixels match, every channel, alpha included.
- **Rendering:** as a temporary test, every drawn layer of `Orbital-Starbase` was set to opacity 128, baked, and the Debug build was run. The Starbase drew half translucent: darkened by the space behind it, its own layers showing through each other, and the rest of the scene unchanged. The file was then restored, and its bake compared byte-identical with the committed art.

## What this forecloses

- **Block compression stays out.** BC formats average colours in 4 × 4 blocks: they blur hard pixel edges and move the hull steps the recolour matches (ADR-001).
- **Premultiplied alpha is not used.** Texels are never filtered (ADR-002), so straight alpha has no fringes to avoid. A future pass that filters sprite texels would revisit this.
- **Additive glow** (light adding to what is below) is a different blend state. It is not built, and would be a second sprite pipeline chosen per sprite.
- **Translucent sprites overlapping each other** mix in draw order. That order is the isometric order (`NeuronClient/DrawOrder.h`), which is right for sprites that do not intersect.
