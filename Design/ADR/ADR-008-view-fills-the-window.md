# ADR-008 — The view grows to fill the window at a whole-number scale

**Status:** accepted, 2026-12-12. Amends the upscale in ADR-002. **Superseded by ADR-009** the same day: the scale is no longer a whole number but the player's zoom, and zoom 1.0 gives exactly the layout below.

## Context

ADR-002 drew everything into a fixed 640 × 360 image and showed it at the largest whole scale that fits, centred, with black bars round it. On any display that is not an exact multiple of 640 × 360, borderless fullscreen therefore showed bars. A 1920 × 1200 display got 60 px above and below at ×3. A 1366 × 768 display got bars on every side at ×2. The owner asked for the bars to go. They chose, over stretching or cropping, to **show more of space**: keep the whole-number scale and let the view grow.

## Decision

- **The scale is chosen as before:** the largest whole *k* with 640*k* ≤ width and 360*k* ≤ height, never below 1. So 640 × 360 is now the **minimum** view, `MIN_VIEW_WIDTH_PIXELS` × `MIN_VIEW_HEIGHT_PIXELS`. Nobody sees less than that, and sprite sizes are still judged against it.
- **The view is the window divided by *k*, rounded up:** ⌈width / *k*⌉ × ⌈height / *k*⌉ internal pixels. Some sizes follow: 1920 × 1080 is 640 × 360 at ×3, as before. 1920 × 1200 is 640 × 400 at ×3, 3440 × 1440 is 860 × 360 at ×4, and 1366 × 768 is 683 × 384 at ×2.
- **Rounding up means the image can overhang the window by less than one scaled pixel,** and that overhang is split evenly. The upscale offset is therefore zero or negative, never positive. Every window pixel shows image, and there are no bars at any size.
- **The internal image is sized to the view.** `SpriteRenderer::Resize` is called with the swap chain's size at start and after every swap chain resize. It recreates the image, after waiting for the GPU, only when the view's size changes. `RenderFrame` refuses a swap chain whose size the renderer was not told about, rather than draw a stale layout. The upscale shader reads the image's size with `GetDimensions` instead of a constant.
- **The scene draws to the view it is given.** The camera centres a view of `Layout().viewPixels` on the ship. The starfield repeats its 640 × 360 pattern across however many periods the view covers.
- Nothing else changes. There is still no sampler, no filtering and no fractional scale (ADR-002), so a pixel is still *k* × *k* display pixels everywhere.

## What this forecloses

- **Black bars,** as a way to fit a window, and any letterboxing of the play area.
- **A fixed amount of world on screen.** How much of the field a player sees now depends on the shape of their display. At a given *k* it varies by less than a factor of two per axis: a 32:9 display at 5120 × 1440 shows 1280 × 360, twice the width of a 16:9 one.

## Left open

- **A cap on the view, for fairness.** In an MMO, a wider display sees more of the field, and so more of the other players. If that matters for play, the view can be capped (for example at 21:9) and the remainder filled with a backdrop that shows no world. That is a design question for when there is player against player.
- **UI anchoring.** There is no UI yet. When there is, it anchors to the edges of the view, not to a 640 × 360 box.
