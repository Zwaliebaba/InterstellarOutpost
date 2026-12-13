# ADR-027 — VGA's default 256 colours as the palette

**Status:** accepted, 2026-12-13, on the owner's decision that day: VGA's default 256-colour palette, chosen for its grey scale and the more spacefaring look it gives. It supersedes ADR-026 (EGA's 64) and ADR-025's "any colour"; ADR-025's alpha stands. Amends ADR-001 (what the bake checks) and ADR-018 (the ramps' colours).

## Context

Earlier the same day the palette became EGA's 64 colours (ADR-026). EGA has four neutrals, black, `555555`, `AAAAAA` and white, so the converted art lost its greys: the hulls turned cyan-white and the station tops teal. The owner wanted the grey scale back and chose the palette that followed EGA, VGA's default 256 colours (DOS mode 13h).

That palette is fixed by the hardware's default DAC table:

- **0–15:** the 16 EGA colours.
- **16–31:** a 16-step grey ramp.
- **32–247:** 216 colours in nine ramps of 24 hues, at three intensities by three saturations. Each ramp runs blue → magenta → red → yellow → green → cyan, on five levels per ramp.
- **248–255:** black.

The DAC levels have 6 bits, and each level v is written here as round(v · 255 / 63). Some emulators use (v << 2) | (v >> 4) instead, which differs by one in a few greys (`2c2c2c` for `2d2d2d`, for example). That leaves 246 distinct colours, 18 of them neutral greys: `000000` `141414` `202020` `2d2d2d` `393939` `454545` `515151` `555555` `616161` `717171` `828282` `929292` `a2a2a2` `aaaaaa` `b6b6b6` `cacaca` `e3e3e3` `ffffff`.

## Decision

- **The palette is VGA's default 256 colours, and alpha is free.** The bake refuses a drawn pixel whose colour is not VGA. It checks each cel rather than the composite, because translucent layers blended over each other make colours in between, as ADR-025 means them to. `Vga.lua` sets each converted RGB sprite's palette to the 256 entries in VGA's order, so palette indices are VGA's indices.
- **Converted from the Apollo originals, not from EGA.** The EGA conversion was reverted first, so no shade was lost twice.
- **One table converted everything:** each of the 46 Apollo colours to one VGA colour (below, and in `Tools/ArtGen/Vga.lua`). How it was chosen:
  - **Apollo's ten greys go to ten distinct neutral greys**, each the closest in lightness. Space is `000000`; Apollo's `090a14`, `10141f`, `151d28` and `202e37` become `000000`, `141414`, `202020` and `2d2d2d`.
  - **Each colour ramp was chosen as a whole:** the VGA colours closest to the Apollo steps that still get strictly lighter from step to step. Closeness is CIEDE2000 with lightness counted double. Greens, tans and oranges were then chosen by hand, because VGA has no mid-light tans and its greens come in only a few lightnesses: `ad7757` → `aa5500`, `c09473` → `ff9e7d`, `25562e` → `00711c`, `75a743` → `55ff55`.
  - **The four hull steps are `454545`, `929292`, `b6b6b6`, `cacaca`**, and no other Apollo colour becomes one of them, so the faction recolour touches exactly what it touched in Apollo. Each faction ramp keeps four distinct steps; the eight are in `Design.md`, "Faction ramps".
- **What was converted:**
  - All 81 sprites under `Art/` except the exempt `Isometric Template`: every cel of every layer.
  - Every colour literal in `Tools/ArtGen`.
  - The game's colour constants (faction ramps, backdrop, HUD text and minimap, stars) and the tests that name them.
- **`Generate.py` converts each Apollo original it reads from git** with `Vga.lua` before working on it.
- **The sidecar keeps its slices sorted by name**, as introduced with ADR-026. Saving through Aseprite reverses the order of the ships' slices, and the game looks slices up by name.

## Measured

- **Conversion:** all 81 sprites converted, and no pixel needed the nearest-colour fallback. Every pixel was Apollo or already VGA.
  - `UI-Hud.aseprite` holds 92 chunks Aseprite doesn't recognise, and the conversion stops Aseprite on it. It was opened and saved once first, as under ADR-026.
- **Bake check:** `BakeSprites.py --check` passes on all 81 sprites. The Apollo `Unit-Fighter` of 813716e7 fails with "15 colours outside the VGA palette".
- **Generators:** `Generate.py --verify` regenerates all 53 generated and converted sprites, bakes them and the committed files, and compares DDS and JSON byte for byte: 53 of 53 match.
- **The palette:** the 256 entries computed by `Vga.lua` and by `BakeSprites.py` were compared with an independent Python implementation, and they match.

## The table

| Apollo | VGA |
|---|---|
| `#090a14` | `#000000` |
| `#10141f` | `#141414` |
| `#151d28` | `#202020` |
| `#202e37` | `#2d2d2d` |
| `#394a50` | `#454545` |
| `#577277` | `#717171` |
| `#819796` | `#929292` |
| `#a8b5b2` | `#b6b6b6` |
| `#c7cfcc` | `#cacaca` |
| `#ebede9` | `#e3e3e3` |
| `#172038` | `#002041` |
| `#253a5e` | `#003971` |
| `#3c5e8b` | `#005571` |
| `#4f8fba` | `#007dff` |
| `#73bed3` | `#00beff` |
| `#a4dddb` | `#7ddfff` |
| `#19332d` | `#204128` |
| `#25562e` | `#00711c` |
| `#468232` | `#00aa00` |
| `#75a743` | `#55ff55` |
| `#a8ca58` | `#beff00` |
| `#d0da91` | `#dbffb6` |
| `#341c27` | `#412028` |
| `#4d2b32` | `#412d35` |
| `#7a4841` | `#714539` |
| `#ad7757` | `#aa5500` |
| `#c09473` | `#ff9e7d` |
| `#d7b594` | `#ffbe7d` |
| `#e7d5b3` | `#ffdbb6` |
| `#602c2c` | `#713939` |
| `#884b2b` | `#715539` |
| `#be772b` | `#ff7d00` |
| `#de9e41` | `#ffbe00` |
| `#e8c170` | `#ffdf7d` |
| `#241527` | `#282041` |
| `#411d31` | `#412031` |
| `#752438` | `#71001c` |
| `#a53030` | `#aa0000` |
| `#cf573c` | `#ff0000` |
| `#da863e` | `#ff7d00` |
| `#1e1d39` | `#202041` |
| `#402751` | `#412041` |
| `#7a367b` | `#713971` |
| `#a23e8c` | `#aa00aa` |
| `#c65197` | `#ff00be` |
| `#df84a5` | `#ff7dbe` |

## What this forecloses

- **Colours are VGA's, not Apollo's.**
  - Mid-light warm colours are scarce, so tans became salmon (`ff9e7d`), and the top steps of the green and stripe ramps are brighter than Apollo's.
  - VGA's colours are either strongly saturated or desaturated at low intensity, so some ramps change saturation between steps.
  - Redrawing for VGA, rather than converting, is how to tune those.
- **The palette is not a free choice per sprite.** A colour VGA lacks has to be approximated by one it has, or by translucency over the colours behind it.
