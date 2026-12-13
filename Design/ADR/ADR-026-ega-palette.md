# ADR-026 — EGA's 64 colours as the palette

*Committed as ADR-023 (2f1d40f5); renumbered the same day, because the asteroid belt (ADR-023) had taken that number first.*

**Status:** superseded the same day by [ADR-027](ADR-027-vga-palette.md) (VGA's default 256 colours): the art was converted again, from the Apollo originals, and `Tools/ArtGen/Ega.lua` was removed (it is in the history at 2f1d40f5). Accepted 2026-12-13, on the owner's decision that day: a palette of 64 colours, 2 bits per channel, like EGA. It supersedes ADR-025's "any colour"; ADR-025's alpha stands. Amends ADR-001 (what the bake checks) and ADR-018 (the ramps' colours).

## Context

The art was drawn in Apollo (46 colours), and ADR-025 had just allowed any 8-bit colour. The owner chose EGA's 64 instead: each of R, G and B is one of `00`, `55`, `AA`, `FF`. Every sprite in `Art/` and every generator in `Tools/ArtGen` used Apollo colours, and so did the game: the faction ramps and hull steps (`GameApp/FactionColors.h`), the backdrop, the HUD's text and minimap colours, and the stars.

EGA has only four neutrals: black, `555555`, `AAAAAA` and white. Apollo's art leans on its cool greys, so mapping each colour to its nearest EGA colour fails. `577277` lands on `aa00ff`, `202e37` on `0000aa`, and several ramps collapse into one step.

## Decision

- **The palette is EGA's 64 colours, and alpha is free.** The bake refuses a drawn pixel whose colour is not EGA. It checks each cel's pixels rather than the composite, because translucent layers blended over each other make colours between the levels, as ADR-025 means them to.
- **One table converted everything:** each of the 46 Apollo colours to one EGA colour, chosen by hand (below, and in `Tools/ArtGen/Ega.lua`). The rules it keeps:
  - Each shading ramp stays in lightness order.
  - The station greys become `555555`, `55aaaa`, `aaaaaa`, `aaffff`, with highlights `ffffff`. `394a50` and `577277` share `555555`, because EGA has nothing neutral between `555555` and `55aaaa`.
  - Each faction ramp keeps four distinct steps. The eight are listed in `Design.md`, "Faction ramps".
  - The four hull steps are `555555`, `55aaaa`, `aaaaaa`, `aaffff`, and come from the hull greys only. That keeps the faction recolour touching what it touched before. The one addition is `577277`, which also becomes `555555`.
  - The engine plume's white core is `ffffff`, which is not a hull step, so the core does not take the faction's colour.
- **What was converted:**
  - All 81 sprites under `Art/` except the exempt `Isometric Template`: every cel of every layer. Each RGB sprite's palette was set to the 64 EGA colours.
  - Every colour literal in `Tools/ArtGen`.
  - The game's colour constants and the tests that name them. Two collisions were fixed by hand: the minimap's safe zone (`000055`, so it does not vanish into black space) and one far-star colour (`0055aa`).
- **The conversions in `Generate.py`** read the owner's Apollo originals from git, so they run `Ega.lua` on each input first. The scripts' own literals (`Deck.lua`'s recolours, `Accents.lua`'s) are EGA and match those inputs.
- **The sidecar lists slices sorted by name.** Saving through Aseprite reversed the order of the ships' 48 slices. The game looks slices up by name, and the footprint is the only prefix lookup and is unique, so the order never mattered. Sorting makes the bake independent of it.

## Measured

- **Conversion:** all 81 sprites converted; no pixel anywhere needed rounding, so every pixel was Apollo or already EGA. `UI-Hud.aseprite` stopped Aseprite (exit 127) partway through. It holds 92 chunks Aseprite doesn't recognise (type 0); opening and saving it once fixed that. Its baked JSON was then compared with the original's: slices and frames identical.
- **The bake check:** `BakeSprites.py --check` passes on all 81 sprites. The committed Apollo `Unit-Fighter` fails with "15 colours outside the EGA palette".
- **The generators reproduce the converted art:** `Generate.py --verify` regenerates all 53 generated and converted sprites, bakes them and the committed files, and compares DDS and JSON byte for byte. 53 of 53 match, after the slice sort.

## The table

| Apollo | EGA |
|---|---|
| `#090a14` | `#000000` |
| `#10141f` | `#000000` |
| `#151d28` | `#000000` |
| `#202e37` | `#000055` |
| `#394a50` | `#555555` |
| `#577277` | `#555555` |
| `#819796` | `#55aaaa` |
| `#a8b5b2` | `#aaaaaa` |
| `#c7cfcc` | `#aaffff` |
| `#ebede9` | `#ffffff` |
| `#172038` | `#000055` |
| `#253a5e` | `#0000aa` |
| `#3c5e8b` | `#0055aa` |
| `#4f8fba` | `#0055ff` |
| `#73bed3` | `#55aaff` |
| `#a4dddb` | `#55ffff` |
| `#19332d` | `#005500` |
| `#25562e` | `#00aa00` |
| `#468232` | `#55aa55` |
| `#75a743` | `#55ff55` |
| `#a8ca58` | `#aaff55` |
| `#d0da91` | `#aaffaa` |
| `#341c27` | `#550055` |
| `#4d2b32` | `#550000` |
| `#7a4841` | `#aa5500` |
| `#ad7757` | `#ffaa55` |
| `#c09473` | `#aaaa55` |
| `#d7b594` | `#ffaa55` |
| `#e7d5b3` | `#ffffaa` |
| `#602c2c` | `#550000` |
| `#884b2b` | `#aa5500` |
| `#be772b` | `#ff5500` |
| `#de9e41` | `#ffaa00` |
| `#e8c170` | `#ffaa55` |
| `#da863e` | `#ff5500` |
| `#241527` | `#000000` |
| `#411d31` | `#550000` |
| `#752438` | `#aa0000` |
| `#a53030` | `#ff0000` |
| `#cf573c` | `#ff5555` |
| `#1e1d39` | `#000055` |
| `#402751` | `#550055` |
| `#7a367b` | `#aa00aa` |
| `#a23e8c` | `#aa55aa` |
| `#c65197` | `#ff55aa` |
| `#df84a5` | `#ffaaff` |

## What this forecloses

- **Shading is coarser.** Several Apollo steps share an EGA colour, so the art has fewer shades than it was drawn with. Redrawing for EGA, rather than converting, is how to get them back.
- **The ships' tops are cyan-white** (`aaffff`), because EGA has no light grey between `aaaaaa` and white. White itself is kept for highlights and the plume core so they stay out of the recolour. A white hull would mean taking white into the hull steps, and the plume core would then turn the faction's colour.
