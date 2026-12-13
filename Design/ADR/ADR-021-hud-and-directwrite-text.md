# ADR-021 — The HUD: an overlay pass at the whole-number scale, with DirectWrite text

**Status:** accepted, 2026-12-13, on the owner's two decisions that day: build the sample screen's HUD with what the game has, and draw its text with DirectWrite. The design is [`Design/HUD.md`](../HUD.md). Settles ADR-002's "Text and UI" left open, differently from how it guessed; supersedes MVP-Combat §0's "No hull or shield readout".

## Context

The game had no interface. The owner asked for the HUD of the sample screen, limited to what the game can fill: a top bar, a minimap and the own ship's panel (`HUD.md` §1). The first answer drew text with a pixel font drawn by Claude; the owner replaced it the same day with DirectWrite, smooth text over pixel-art panels.

Four things had to be decided:

- where in the frame the HUD is drawn, and at what scale, given that the world now zooms smoothly (ADR-009);
- how DirectWrite's text reaches a Direct3D 12 renderer that has no Direct2D and binds no sampler for sprites (ADR-002);
- how panels and bars are addressed in the art;
- what the HUD reads from the game.

## Decision

- **A third pass, the overlay, drawn straight into the window.** After the sprites go into the internal image and the image is scaled into the back buffer, `SpriteRenderer::RenderFrame` draws the overlay over it, in window pixels. ADR-002 had guessed that UI would go into the 640 × 360 image; since ADR-009 that image is scaled by *k* × zoom, so anything in it would grow, shrink and soften with the wheel. Drawn after the scale, the HUD keeps its own scale and text gets the window's full resolution.
- **The HUD's scale is *k*, the standard level's whole number, whatever the zoom.** `OverlayBatch` takes the scale and turns art pixels into window pixels; art is only ever drawn at whole multiples of it. At zoom 1.0 a HUD art pixel is exactly a world art pixel. `HUD.md` §2 gives the reasons against following the zoom.
- **One instance per rectangle, read from a structured buffer.** An `OverlayInstance` is 44 bytes: window position and size, a texel rectangle, a texture slot, a BGRA tint and a ramp index. `OverlayVS` stretches the texel rectangle over the window rectangle; `OverlayPS` reads the texel with `Load` (still no sampler for anything but the upscale), multiplies it by the tint, and applies the ramp swap of ADR-018 when the ramp index is set, so the portrait in the ship panel is in its faction's colours. A solid rectangle (`SOLID_COLOR_SLOT`) needs no texture. Each frame resource has its own upload buffer of `MAX_OVERLAYS_PER_FRAME` (8192) instances, 360 448 bytes (arithmetic: 8192 × 44).
- **The overlay is alpha-blended**, source alpha over inverse source alpha, the only blended draw in the renderer. Art texels are opaque or fully transparent (a transparent texel is discarded, as in the sprite pass), so blending changes nothing for them; it is there for the edges of glyphs.
- **Text: DirectWrite rasterizes each glyph once, on the CPU, into an atlas** (`Neuron::GlyphRasterizer`, Windows only). For each character it builds a one-glyph run, asks `IDWriteFactory2::CreateGlyphRunAnalysis` for it with `NATURAL_SYMMETRIC` rendering and grayscale antialiasing, and reads the coverage with `CreateAlphaTexture(DWRITE_TEXTURE_ALIASED_1x1)`: one byte per pixel. `GlyphAtlas::Pack` (portable) shelf-packs the glyphs, tallest first, into white texels with the coverage as alpha; the overlay's tint colours them. The atlas is uploaded with the sprites' `LoadTexture`, into the same 128-slot table, and replaced in place (`ReplaceTexture`) when *k* changes.
  - **Not Direct2D over D3D11On12.** It would bring a second device, a wrapped back buffer, acquire and release round every frame, and a flush between the two APIs, all for a few dozen short labels that change once a second at most. It would also draw text into the back buffer outside the overlay's order, so a glyph could not sit under a later panel. The atlas keeps every draw in one pass of one API and makes text one more instance in the buffer.
  - **Not `IDWriteTextLayout`.** The HUD's strings are single short Latin labels. Laying them out from per-glyph advances and the font's kerning pairs (`IDWriteFontFace1::GetKerningPairAdjustments`) is a few lines of arithmetic in `GlyphAtlas::Layout`, portable and unit-tested on Linux, with no COM object made per frame and no custom `IDWriteTextRenderer`. The cost is what it does not do (below).
  - **Pixel snapping.** The pen advances in fractional pixels and each glyph is placed at the pen rounded to a whole window pixel. Each glyph was rasterized with its pen on a whole pixel and is drawn texel for pixel, so it is never resampled; what is lost is the pen's fraction, at most half a pixel per glyph.
- **The font is Segoe UI from the system collection**: Bold (700) at 7 art pixels for headings, Semibold (600) at 5.5 for the rest. It is never shipped, so R14 is untouched: the only new dependency is the Windows SDK's `dwrite.h` and `dwrite.lib`, linked by the executable. If the family is missing the rasterizer falls back to the system's message font (`SPI_GETNONCLIENTMETRICS`) and then to the collection's first family, and says which in the debugger's output. A character the font lacks (glyph index 0) is left out of the atlas and drawn as `?`.
- **The art is one sheet addressed by slices** (`Art/UI/UI-Hud.aseprite`, `Design.md`, "UI art"). `BakeSprites.py` already exported slices; a slice's nine-patch centre is now read too (`SpriteSlice::centerPixels`, relative to the slice and checked to lie inside it). `ReadHudArt` finds each piece by name, checks it has the centre it needs and lies inside the frame's trimmed cell, and fails the load naming the slice otherwise. `OverlayBatch::AddNineSlice` draws a nine-slice in whole art pixels, clamping its corners on a rectangle too small for them.
- **The engine knows nothing of the HUD** (R9). `OverlayBatch`, `GlyphAtlas` and `GlyphRasterizer` are in `NeuronClient`; what to show, where, and in which colours is `Game::Hud` and `Game::Minimap` in `GameApp`. `FlightScene` builds a `HudFrame` from what it is about to draw and hands the result to `SpriteRenderer::DrawOverlays`.
- **What the HUD reads** (`HUD.md` §8): the client tick count, F8's delay (`FlightScene::SetDebugDelay`, called beside the title update in `Main.cpp`), the own ship's hull, shield, class and faction from the newest snapshot, the own ship and the others where the frame draws them, and the camera and view size. Hull and shield arrive as percentages (ADR-010); the panel turns them into points with the class's full values from `CombatTuning.h`. The class-to-full mapping duplicates the server's in `GameLogic` (`FlightServer.cpp`, where each ship's `Durability` is made), which the client cannot reference.
- **The minimap's safe zone is drawn from a client-side copy of the zone's shape**: the Starbase's footprint grown by `SAFE_ZONE_TILES`. It decides nothing; the server's `SafeZones` does.

## Measurements

- **The art**: `UI-Hud.aseprite` bakes to one 46 × 23 cell, from `python3 Tools/BakeSprites.py`'s own summary line.
- **The overlay at the start position, 1920 × 1080, ×3: 327 rectangles a frame**, of which 247 are art and map and 80 glyphs. Counted by a scratch program that links the portable `Hud`, `Minimap`, `OverlayBatch` and `GlyphAtlas` with the baked sidecar and a stand-in font of one rectangle per non-space character, with four other ships sensed. Real fonts give the same count, since each visible character is one rectangle.
- **`Hud::Build` costs about 0.1 ms a frame unoptimized** (g++ `-O0`, the same program, 1 000 builds on this container's 2.1 GHz Xeon), once the minimap's ground is kept between frames. Recomputing the ground every frame cost 2.3 ms unoptimized and 0.1 ms at `-O2`, so `Hud` keeps it until the map moves by a cell. This is Linux and g++, not MSVC; it says the HUD is cheap, not what it costs on the owner's machine.
- **Tests**: 35 new tests (15 in `NeuronClientTests/OverlayTests.cpp`, 18 in `GameAppTests/HudTests.cpp`, 2 in `SpriteFileTests.cpp`); 282 tests pass on Linux with g++, clang++ and g++ with AddressSanitizer and UndefinedBehaviorSanitizer, through a shim of the unit-test framework.

## What this forecloses

- **Text is one line of left-to-right, unshaped text.** No wrapping, no bidirectional text, no ligatures, no fallback to another font for a missing character. A chat window, translated text or player names in other scripts would need `IDWriteTextLayout`, and probably a glyph cache keyed by glyph index rather than by character. That is a new decision when there is such text.
- **The glyph set is fixed when the atlas is made** (printable ASCII and ±). A new character needs a new entry in `HudCodePoints`.
- **Every font is rasterized again when *k* changes.** That is a window resize across a whole-number boundary: rare, and a few hundred glyphs.
- **The HUD does not follow the zoom**, and a 1366 × 768 window gets it at ×2, where its pixels are 2 × 2. A player who wants a larger or smaller HUD would need a setting, which this does not provide.
- **The client duplicates two server facts**, the full hull and shield per class and the safe zone's shape. A class or a zone added on the server needs the client's copy changed with it, until the snapshot or a sector description carries them.

## Left open

- **Gamma.** Glyph edges are blended in the back buffer's `B8G8R8A8_UNORM` space, not in linear light, so light text on a dark panel looks a little thinner than DirectWrite's own rendering would. ClearType's subpixel coverage is not used; grayscale is.
- **The sector's name.** Sectors have none yet; the top bar shows the sample screen's "Sector A-17".
- **Everything the sample screen shows that the game cannot fill** (`HUD.md` §1), and any mouse interaction with the HUD.

## Verification

Built and run on Linux with the portable code, as above. `SpriteRenderer.cpp`, `GlyphRasterizer.cpp`, `FlightScene.cpp` and `Main.cpp` pass a MinGW syntax check against its Windows SDK headers, and clang-tidy with a MinGW target finds nothing new in them. `OverlayVS.hlsl` and `OverlayPS.hlsl` compile with dxc (`vs_6_0`, `ps_6_0`). **Nothing here has been run on Windows**: whether DirectWrite gives the expected coverage from the 1x1 texture, how the text looks over the panels, and the MSVC build are for CI and the owner's machine.
