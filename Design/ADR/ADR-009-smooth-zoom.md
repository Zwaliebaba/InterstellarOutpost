# ADR-009 — Smooth zoom: the view resampled to the window at any scale

**Status:** accepted, 2026-12-12. **Supersedes ADR-008**, and amends the upscale pass of ADR-002 and the "no mipmaps" reasoning of ADR-001. **Amended the same day:** space has no edge, and the camera follows the ship at every zoom (see the end).

## Context

ADR-008 showed the view at a whole-number scale: 640 × 360 art pixels at least, ×3 on a 1920 × 1080 display, with the view growing to fill other shapes. The owner then dropped the whole-number rule (`Design.md`, "View and zoom"). The view is drawn at the display's native resolution, and the player zooms smoothly with the mouse wheel. Zoom 1.0 is the old standard level and the closest the player can come. Zooming out goes until the whole battlefield fits the display, with the sprites scaled down. Today the battlefield is the 48 × 48 field.

Three things had to be decided:

- how pixel art is shown at a scale that is not a whole number;
- how far out the zoom goes, and what the camera does on the way;
- how this reaches the renderer without recreating a render target every frame of a zoom.

## Decision

- **The internal image stays: sprites are still drawn 1:1, in art pixels, with the same draw order and projection.** Only the upscale pass changes. `ComputeViewLayout` (`NeuronClient/ViewLayout`) replaces `ComputeUpscaleLayout`:
  - `standardScale` is ADR-008's *k*, the largest whole number at which 640 × 360 fits.
  - `windowPixelsPerArtPixel` is *k* × zoom.
  - The view is ⌈window ÷ that⌉ art pixels, and covers the window with less than one art pixel over, split evenly to a whole window pixel.
  - At zoom 1.0 every number is what ADR-008 gave.
- **The image is sized once for the furthest zoom, and each frame draws into its top-left corner.** `SpriteRenderer::Resize` takes the furthest zoom and allocates the view that zoom needs; `SetZoom` only changes the layout. A zoom never recreates a resource or waits for the GPU. The sprite pass's viewport and the upscale pass both read the current view size. At 1920 × 1080 the image is 1600 × 900 (5.8 MB), against 640 × 360 before. That figure is asserted in `ViewLayoutTests`.
- **Enlarging is sharp bilinear.** Inside an art pixel the colour is flat; where two art pixels meet on a window pixel, they blend across that one pixel. At a whole-number scale every window pixel falls inside one art pixel, so zoom 1.0 is exactly the nearest-neighbour image of ADR-002. Between whole scales, each art pixel edge is at most one window pixel soft, and art pixels never come out unevenly wide. The alternative, nearest neighbour at a fractional scale, makes some art pixels a window pixel wider than others, and the pattern crawls as the camera moves.
- **Shrinking is a box filter of the finished image.** Below one window pixel per art pixel, each window pixel averages the art pixels under it, with up to 4 × 4 bilinear taps. This is why there are still no mipmaps (ADR-001). The image being shrunk is the composited, fully opaque frame, not the sprites, so there are no transparent edges to fringe and no per-sprite mip chain to bake. Averaging produces colours outside Apollo on screen; the art itself stays in the palette.
- **The upscale pass gets one sampler.** A static linear, clamped sampler at `s0`, visible to the pixel shader only. Sprites still read every texel with `Load`, so no filtering reaches the sprite pass.
- **The furthest zoom fits the whole field.** `FieldZoom` (`GameApp/ViewZoom`) is the zoom at which the field's projected 1536 × 768 pixels, plus a 32 px margin, fit the window, and never above 1.0. At every 16:9 size it is 0.4: 1.2 window pixels to an art pixel at 1920 × 1080. Sprites are therefore never shrunk below their drawn size on a 1080p or larger 16:9 display; the box filter only runs on smaller windows. `MAX_VIEW_SIDE_PIXELS` (16 384, Direct3D 12's limit on a texture's side) bounds the zoom further out, for battlefields larger than this one.
- **The wheel zooms in steps of ⁴√2, eased in log space.** One notch multiplies the target zoom by 2^(±1/4), so four notches halve or double what the view shows across. The zoom closes the gap by a factor of *e* every `ZOOM_SMOOTHING_SECONDS` (80 ms), so it feels the same at every depth. A fraction of a notch, from a fine wheel or a touchpad, zooms by that fraction of a step. Zoom is presentation: it runs on the render clock and never reaches the server.
- **The camera centres on the field as the zoom goes out.** At zoom 1.0 the camera is exactly what it was (`MVP-Flight.md` §6): its centre is held inside the field's projected bounds. Zooming out pulls those bounds in by a growing part of the half view, in proportion to how far out the zoom is between 1.0 and the furthest. Where the two bounds meet, the view centres on the field. So the ship stays in view at every zoom (`TheShipStaysInViewAtEveryZoom`), and all the way out the whole field shows (`AllTheWayOutTheViewIsCenteredOnTheField`).
- **The camera still moves in whole art pixels.** Ship and world stay locked to one pixel grid, as ADR-002 requires. Between whole scales, a one-art-pixel step of the camera is a fractional number of window pixels, so the image re-samples as it scrolls.

## Consequences and what this forecloses

- **Pixel art is exact only at whole-number scales.** That is zoom 1.0 and, on large displays, a few levels on the way out. Everywhere else it is very slightly soft at art-pixel edges. This was the owner's choice over whole-number steps.
- **Icons are not built.** At this field's size no ship gets small enough to need one (`Design.md` keeps the icon set open). When a sector is large enough that a ship would fall below the icon size, the scene draws icons instead of scaling sprites into specks. Neither the internal image nor the upscale pass has to change for that.
- **The starfield repeats on its 640 × 360 period.** All the way out, about two and a half periods show across and the pattern can be noticed. Stars are single art pixels, so between whole scales they blend across two window pixels and look dimmer. Neither is addressed here.
- **Zoom-out is bounded by the battlefield, not by a world-space number shared by every display.** A 4K and a 1080p display both see the whole field, no more. Sensor range (`Design.md`) decides which ships a player is sent at any zoom.
- **Mouse wheel only**, as the owner chose. There is no key for zoom.

## Verification

Measured on Linux with the portable code and a shim of the unit-test framework, built with g++ and clang++: all 112 tests pass, including the layout's coverage over a sweep of window sizes and zooms, the field fit, the wheel's steps and easing, and the camera. `SpriteRenderer.cpp`, `Window.cpp`, `FlightScene.cpp` and `Main.cpp` pass a MinGW syntax check against the Windows SDK headers. The HLSL and the Windows build are checked by CI. How it looks was not seen from here: it has to be run on the owner's machine.

## Amendment, 2026-12-12: space has no edge

The owner removed the field's wall (`Design.md`, Universe shape and MVP field): a ship flies on past the station field in any direction, and the camera follows it at every zoom. That replaces two decisions above.

- **The camera follows the ship, at every zoom and everywhere.** `Camera::TopLeftPixels` centres the view on the ship plus the lookahead and holds it inside nothing. The zoom-out pull toward the field's centre, and `ZoomOutProgress` that drove it, are gone. Pixel snapping is unchanged: the ship's rounded anchor plus the separately rounded lookahead.
- **The furthest zoom is a fixed area, not the battlefield.** `FieldZoom` is unchanged in value (0.4 at every 16:9 size), but it now means an area the size of the station field round the ship. From the field's centre that is the whole field (`AllTheWayOutFromTheCenterTheWholeFieldIsInView`). Every display therefore sees the same world area at its furthest zoom, which replaces "bounded by the battlefield" above; sensor range still decides which ships are sent.
- **The simulation has no field.** `ShipFlight::Step` and `LaserShots` no longer take the field rectangle: a ship is stopped only by station footprints (`NothingHoldsTheShipInsideTheField`), and a shot ends on a station or at the end of its lifetime (`AShotFliesOnPastTheFieldUntilItsTimeRunsOut`). `FieldWorld()` remains as the square the stations are placed in.

**What it forecloses, and what it doesn't.** Positions stay `float` tiles. That is exact to well under a pixel for any distance a session will fly, but not unbounded: a float's step reaches a tick's movement at top speed (4 tiles/s ÷ 60 ticks ≈ 0.067 tiles) at about 2^19 ≈ 520 000 tiles from the origin, about 36 hours of flight at top speed, and beyond that the ship moves in visibly uneven steps; past 2^21 ≈ 2 100 000 tiles it cannot move at all. Projected pixels are `int` and overflow far beyond that. When the universe needs distances of that order, sector-local coordinates (a sector origin plus a float offset) are the fix, and that is a decision for when sectors are built. Those figures are arithmetic on IEEE-754 single precision (a 24-bit significand), not measurements.
