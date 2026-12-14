# ADR-001 — Sprite textures: baked from `.aseprite` by a Python tool into DDS and JSON

**Status:** accepted, 2026-12-12

## Context

The art in `Art/` is the owner's Aseprite work: 63 game sprites with 2,308 frames, tagged per direction and state, with `Pivot_D<n>`, `Engine_D<n>` and `Gun_D<n>` slices marking points on the ships (`Design/Design.md`, "Art in `Art/`"). The renderer is Direct3D 12 (R12) and has to load textures plus the frame, tag and slice data for each sprite.

Neither Aseprite nor its MCP server writes DDS. Aseprite is a paid app and is not installed on the CI runners, so a pipeline that runs Aseprite (its command line, or a Lua script inside it) could only ever run on the owner's machine, and its output would have to be exported by hand and committed. R14 rules out a texture library for the game, but not a development tool under `Tools/`.

The palette lock (`Design.md`: Apollo only, fully opaque, normal blending, a `BG` backdrop) makes the `.aseprite` format simple to composite: drawing the visible layers in order, opaque pixels over what is below, gives the exact image.

## Decision

**`Tools/BakeSprites.py`** reads `.aseprite` files itself, following the published file format, and needs only the Python standard library. One run turns each sprite into a texture and a JSON sidecar.

- **What is baked:** every `.aseprite` file under `Art/` except the drawing guides (`8directionanimation`, `8directiongraph`, `Isometric Template/`) and the `Directional-*` still sheets. Those sheets hold the faction ramp proposals in their later frames, and the ships' `Idle_D<n>` tags replace their still facings. *Amended 2026-12-12:* the `Directional-*` sheets were deleted (Design.md), so only the drawing guides are excluded now. *Amended 2026-12-13:* the two 8-direction guides were deleted too, so only `Isometric Template/` is excluded.
- **Compositing:** visible layers above `BG`, in layer order and cel z-index order; `BG`, hidden layers and reference layers are left out.
- **The conventions are enforced, not repaired.** A file fails the bake, with a message naming the frame and the layer, if:
  - its bottom layer is not `BG`;
  - a drawn layer or cel has opacity below 255 or a blend mode other than normal;
  - a pixel is semi-transparent;
  - a composited colour is outside Apollo;
  - a station (`Art/Orbitals`, `Art/Structures`, except `Orbital-Aerostat`) lacks exactly one `Footprint_<a>x<b>` slice whose rectangle is 16·(a + b) × 8·(a + b) px, the same in every frame and inside the canvas (`Design.md`, added 2026-12-12);
  - a frame lasts less than 20 ms (`Design.md`, "Frame durations", added 2026-12-12). The error names every short frame. Measured: the shortest frame in the 63 baked sprites is 25 ms (`Orbital-Defenseplatform1`, read from the sidecars), and a copy of `Spaceship-Frigate` with its D7 frames set back to 7 ms fails, naming frames 106–112.

  The tool never snaps a colour or bakes an opacity itself; that was done once, in the art, and the check keeps it that way.
- **Pixel format:** `DXGI_FORMAT_B8G8R8A8_UNORM`, uncompressed, one mip level, in the legacy DDS header (masks `00FF0000 / 0000FF00 / 000000FF / FF000000`). Every loader and viewer reads that header as `B8G8R8A8_UNORM`, and a hand-written loader (R14) needs only the 128-byte header.
  - **No block compression:** BC1–BC7 average colours inside 4 × 4 blocks, which breaks hard pixel edges and moves colours off the Apollo palette. Faction recolouring needs the exact colours.
  - **No mipmaps:** sprites are always drawn 1:1 into the internal image. Zooming out shrinks that finished, opaque image in the upscale pass (ADR-009), never a sprite texture, so no texture needs a mip chain.
- **Layout:** one texture per sprite file, not one atlas for the game.
  - Each frame is trimmed to its opaque pixels.
  - Frames with identical pixels are stored once: 2,308 frames become 1,805 stored cells.
  - Cells are packed on shelves, tallest first, rows about as wide as the square root of the total area, with a 1 px transparent gap between cells.
- **Sidecar** (`<Sprite>.json`, version 1):
  - texture name, size and format;
  - the canvas size;
  - `cells`: rectangles in the texture;
  - `frames`: a cell index or `null` for an empty frame, the trimmed cell's offset in the canvas, and the duration in ms;
  - `tags`: name, first and last frame, direction;
  - `slices`: name and keys, in canvas pixels.

  Everything is in the sprite's own canvas coordinates, so a slice and a frame offset need no conversion against each other.
- **Output:** `x64/Sprites/<folder>/<Sprite>.dds` and `.json`, mirroring `Art/`. It is build output: covered by `x64/` in `.gitignore` and never committed (AGENTS.md §2). The art is the source.
- **CI** runs `python3 Tools/BakeSprites.py --check` on every push. `--check` reads, validates and packs every sprite but writes nothing, so a commit that breaks an art convention fails the build.

## Measurements

| What | Figure | How it was measured |
|---|---|---|
| Correctness | 2,308 of 2,308 frames identical, 0 differences | For every baked sprite, Aseprite 1.3.18 composited each frame with `BG` hidden (Lua `Image:drawSprite`) and dumped the raw RGBA. A script rebuilt every frame from the DDS and the JSON and compared them byte for byte, after clearing colour from fully transparent pixels. Tags (name, range, direction), slices (name, bounds) and frame durations were compared the same way. |
| Indexed colour | Identical output | `Unit-Fighter` converted to indexed colour in Aseprite, baked, and the DDS compared with `cmp` against the bake of the RGB original. |
| Rejection | Every violation caught | One copy of `Unit-Fighter` per rule: layer opacity 150, multiply blend, cel opacity 128, one pixel at alpha 100, one `#ff00ff` pixel. Each failed with the matching message. A hidden layer at opacity 10 with semi-transparent pixels was correctly ignored. The pre-lock Cruiser and Aerostat from git (no `BG`) and `Directional-Battleship` (off-palette faction ramps) failed as well. |
| Size | 12.3 MiB of texture, against 50.0 MiB uncompressed at full canvas size | The sum of `width × height × 4` over the 63 sheets, and of `frames × canvasWidth × canvasHeight × 4`. The largest sheet is `Cover Art/Upgrades-Spreadsheet`, 1006 × 862 (3.3 MiB). The largest ship sheet is the Carrier, 566 × 610. |
| Time | 1.2 s for all 63 sprites | Three runs of the full bake on the owner's Windows 11 machine, Python 3.14.7, each reporting 1.2 s from the tool's own timer. |

*2026-12-14: `Cover Art/Upgrades-Spreadsheet` was deleted at the owner's word (`Design.md`, "Art in `Art/`"), so the sheet the Size row names as the largest no longer exists. The figures above are those of 2026-12-12. Measured the same way today, from the sheet sizes `Tools/BakeSprites.py --check` prints, the bake is 82 sheets and 54.3 MiB of texture, and the largest sheet is the Battleship, 1390 × 1458 (7.7 MiB).*

## What this forecloses

- **No GPU texture compression for sprites.** If memory ever matters, the answer is fewer or smaller sheets or a palette-index texture, not BC.
- **No colour correction in the pipeline.** A colour outside Apollo is an error in the art, fixed in Aseprite.
- **No layer effects:** no blend modes, layer opacity or semi-transparency in drawn layers. Glows and shadows are drawn as opaque Apollo pixels. Changing this means changing the compositor and the conventions together.
- **One texture per sprite.** Drawing two sprites means two texture bindings unless the renderer uses a descriptor table or texture array. Merging sheets into an atlas later is possible and would not change the sidecar's frame, tag or slice data, only which texture a cell lives in.
- **Tilemap layers and cels are not supported**; the tool fails on them. No file uses them today.

*Amended 2026-12-13 by [ADR-025](ADR-025-full-color-and-alpha.md): the bake accepts any 8-bit RGBA colour and composites semi-transparent pixels, cel opacity and layer opacity as Aseprite does; it no longer checks against Apollo or rejects translucency. Blend modes stay refused, and so does block compression.*

## Left open

- **Faction recolour.** The faction ramps are still open in `Design.md`. BGRA with exact Apollo colours supports either a lookup keyed on colour in the shader or a later R8 palette-index output from the same tool.
- **Where the bake runs in the game build.** When the solution exists, the game's project runs the tool, or loads the output it wrote. That is decided with the renderer's ADR.
