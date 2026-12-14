# The HUD — top bar, minimap and ship panel

**Status: drafted and built 2026-12-13 from the owner's two decisions (§0); engineering in [ADR-021](ADR/ADR-021-hud-and-directwrite-text.md). Built and unit-tested on Linux, syntax-checked against the Windows SDK; not yet run on the owner's machine.**

The owner's sample screen, [`Reference/Sample-Screen.png`](Reference/Sample-Screen.png), shows a full strategy interface: resources across the top, objectives on the left, a minimap, a ship panel with orders, and tabs for fleets, build, research and logistics. This slice builds **the parts of it the game can already fill**, laid out where the sample screen puts them, and leaves the rest out until there is a system behind it (§1).

The markers are those of [`MVP-Flight.md`](MVP-Flight.md): **settled** parts carry the owner's date. **Proposed** parts are Claude's design, built in the same commit as ADR-021; the owner can change any of them.

---

## 0. Owner's decisions — *settled 2026-12-13*

1. **Build the HUD shown in the sample screen**, showing only what the game has.
2. **The HUD's text is drawn with DirectWrite**, smooth text over the pixel-art panels. It replaces "a pixel font drawn by Claude", the first answer the same day. Panels, bars, the emblem and the minimap frame stay pixel art.
3. **A hull and shield readout is in.** That supersedes MVP-Combat §0's fourth decision ("No hull or shield readout").

---

## 1. Scope — *proposed*

| Element | Where | Shows |
|---|---|---|
| Top bar | The window's whole width, at the top | The chevron emblem and **INTERSTELLAR OUTPOST**; a sector marker and the sector's label; on the right, F8's debug delay and the session clock **T+ hh:mm:ss** |
| Minimap | Bottom left | The sector round the ship: space, stations, the safe zone with its edge, sensed ships as blips (own side cyan, everyone else red), the own ship, and the view's outline |
| Ship panel | Bottom right | The own ship's sprite in its faction's colours, its class name, and the **hull** and **shield** bars with their points |
| Objectives and comms | Top left, under the top bar | The story's chapter, goal and hint, and the Steward's lines with the skip offer's buttons ([`Story.md`](Story.md) §2, [ADR-036](ADR/ADR-036-story-panels.md)) |

**Display only, with two exceptions.** A click on a Miner's row in the Miners panel selects it ([`MVP-Mining.md`](MVP-Mining.md) §6), and a click on the skip offer's buttons answers it ([ADR-036](ADR/ADR-036-story-panels.md)). A click anywhere else on a panel is the HUD's and is dropped; everywhere else it goes to the world, to select and order Miners ([ADR-029](ADR/ADR-029-mouse-selection-and-orders.md)). The window title keeps the delay as well (MVP-Combat §6).

**Story text wraps.** Every other text on the HUD is one line. The story's goal, hint and Steward lines break at spaces to the panel's width (ADR-036).

**Left out, because no system exists behind them yet:**

- the resources (credits, metal, crystal, energy) and population counts;
- pause and game speed, and the settings gear;
- the base's name ("UED Outpost");
- the fleets, build, research and logistics tabs;
- the order buttons (move, attack, patrol, stop and the rest);
- ship names and hull numbers ("Asteria", "F-1146"): ships have no names;
- the buttons down the minimap's side.

**Placeholders.** Sectors have no names yet (`Design.md` §2), so the label is the sample screen's own, **Sector A-17**, until they do. The session clock counts the client's ticks since the game started, which is the only session there is.

---

## 2. Scale and anchoring — *proposed*

**The HUD is drawn at the standard level's whole-number scale, whatever the zoom.** That scale is *k*, `ViewLayout::standardScale`: the largest whole number at which 640 × 360 fits the window (×3 at 1920 × 1080, ×2 at 1366 × 768, ×6 at 3840 × 2160). One art pixel of the HUD is *k* × *k* window pixels, always.

**Why not the world's scale.** ADR-009 lets the world be resampled at *k* × zoom, a fractional scale, sharp bilinear when enlarging and a box filter when shrinking. That is right for a scene the player zooms through. It is wrong for an interface:

- **It would be soft.** Between whole scales every art pixel edge blends across a window pixel. A world in motion hides that; a still panel with thin lit edges and a 1-pixel bar rim does not.
- **It would move.** The HUD would grow and shrink with the mouse wheel and slide under the player's eye. Readouts belong where the eye left them.
- **At zoom 1.0 they agree.** There the world is drawn at *k* too, so a HUD art pixel is exactly a world art pixel, which is the level sprite sizes are judged at (`Design.md`, "View and zoom").

So the HUD is a third pass, drawn straight into the window after the world has been scaled into it (ADR-021). It is not drawn into the internal image, which ADR-002 had left open as the place for UI.

**Anchoring.** Every element hangs from a corner of the window, a whole number of art pixels in from it:

- the top bar from the top edge, across the full width, its left-hand content from the top-left corner and its right-hand content from the top-right;
- the minimap from the bottom-left corner, `HUD_MARGIN_ART_PIXELS` (4) in from both edges;
- the ship panel from the bottom-right corner, 4 in from both edges.

An element counts its own art pixels from its own corner, so on a window that is not a multiple of *k* (1366 × 768 at ×2) each element stays on its own pixel grid, and the left and right halves need not share one. Between the elements the world shows, at whatever zoom the player has chosen.

---

## 3. The top bar — *proposed*

16 art pixels high (48 window pixels at ×3), the full width of the window. Measured from the left, in art pixels:

| Item | Where |
|---|---|
| Emblem | 13 × 11, top-left corner at (6, 1) |
| **INTERSTELLAR OUTPOST** | Heading font, baseline 9, from x 24, `#ebede9` |
| Separator | 1 × 10, 6 after the title's end (rounded up to the art-pixel grid), from y 2 |
| Sector marker | 4 × 4, cyan, 6 after the separator, from y 4 |
| **Sector A-17** | Body font, 3 after the marker, `#c7cfcc` |

From the right:

| Item | Where |
|---|---|
| **T+ 00:12:34** | Body font, its end 6 from the window's right edge, `#ebede9` |
| Separator | 6 before the clock's start, rounded to the grid |
| **Delay off (F8)** or **Delay 100 ± 20 ms (F8)** | Body font, its end 6 left of the separator, `#819796` |

Every text sits on baseline 9.

**The safe zone label.** While the own ship is inside a safe zone, where its gun holds fire, the top bar says **`Safe zone`** after the sector label, behind a separator laid out as the ore readout's is, in the body font in `#ebede9`; the ore readout follows it. It is absent, and the bar is as laid out above, everywhere else (built 2026-12-13, [ADR-038](ADR/ADR-038-no-fire-in-safe-zones.md)).

---

## 4. The minimap — *proposed*

**The map is 96 × 48 art pixels inside a 2-pixel frame** (100 × 52 in all; 300 × 156 window pixels at ×3). **One art pixel of the map is one cell.**

**It is drawn as the view is: projected, not top-down.** The sector is shrunk from projected pixels by a whole number, `MINIMAP_PIXELS_PER_CELL` (16), each way. The view's rectangle is then a rectangle on the map, a station's footprint is the diamond the player sees, and "up" on the map is up on the screen.

**Where its scale comes from.** 96 × 48 cells at 16 projected pixels each cover 1536 × 768 projected pixels, which is the station field's projected size: the area `Design.md` says the furthest zoom shows round the ship ("an area the size of the station field around the ship"). The map therefore shows what the player could see by zooming all the way out, no more. The furthest zoom actually shows a little more than that, because it adds a 32-pixel margin and the window is 16:9 rather than 2:1 (1600 × 900 projected pixels at 1080p, ADR-009). At that zoom the whole map is in view and the view's outline falls just outside it, so none of it is drawn.

**It is centred on the ship, snapped to the cell grid.** The map moves a whole cell at a time, rather than its ground shimmering as the ship moves by fractions of a cell.

**What it draws, back to front:**

| Layer | How | Colour |
|---|---|---|
| Space | Every cell | `#090a14` |
| Safe zone | Cells whose centre is inside the zone | `#10141f` |
| Zone edge | Zone cells beside a cell outside it | `#468232` |
| Stations | Cells whose centre is inside a station's footprint | `#577277` |
| View | The outline of the cells the view touches, as much of it as is on the map | `#819796` |
| Others | A 2 × 2 blip each: cyan `#73bed3` if the ship is of the own faction, red `#cf573c` otherwise | |
| Own ship | A 3 × 3 plus in `#ebede9` | |
| Frame | A nine-slice over the edge, its corners bracketed in cyan | |

A blip that would cross the map's edge is left out, so blips never draw over the frame.

**What it knows.** Stations come from the MVP's placements (`StationField.h`). **The safe zone is the client's own copy of the server's rule**: the Starbase's footprint grown by `SAFE_ZONE_TILES`, rounded at the corners. Who is safe stays the server's decision (`GameLogic`, `SafeZones`); the map only draws where it is. **Ships are those the player is sent**, as the delayed timeline draws them, so the map shows exactly what the sensors reach (`Design.md`, "Sensors"). This settles [`MVP-Network.md`](MVP-Network.md) §4's "Nothing marks the edge on screen": the minimap does.

---

## 5. The ship panel — *proposed*

**160 × 52 art pixels** (480 × 156 at ×3), a nine-slice panel. From its top-left corner:

| Item | Where |
|---|---|
| Portrait well | (4, 4), 52 × 44, a dark nine-slice well |
| The ship | Its `Idle_D13` frame, with `Pivot_D13` at (30, 26), in its faction's ramp (ADR-018); gone while the ship is lost |
| Class name | Heading font, baseline (62, 15), `#ebede9`: **Frigate** |
| **HULL** | Body font, from x 62, `#819796`, on the hull bar's line |
| Hull bar | A well 46 × 5 at (86, 24), filled inside its 1-pixel rim in the green ramp `#a8ca58` `#75a743` `#468232` |
| **SHIELD** and its bar | The same at y 36, filled in the blue ramp `#a4dddb` `#73bed3` `#4f8fba` |
| Values | **80 / 100** in the body font, right-aligned at x 156, `#ebede9` |

A bar's label and value stand on the line 4 below the bar's top. **The fill rounds up**: any part of an art pixel fills it, so only 0 % shows an empty bar. **The values are points, not percentages**: the snapshot carries percentages (ADR-010), and the panel shows the percentage of the class's full hull or shield, rounded down as the server rounded it. While the ship is lost, both bars show 0.

---

## 6. Text — *settled 2026-12-13 (DirectWrite); the details proposed*

**DirectWrite rasterizes each glyph once, on the CPU, into an atlas texture**, and the overlay pass draws a glyph as a tinted rectangle of it (ADR-021). Text is drawn at the window's own resolution, so it is smooth, not pixelated, while the panels behind it stay pixel art.

| | Heading | Body |
|---|---|---|
| Face | Segoe UI Bold (700) | Segoe UI Semibold (600) |
| Em | 7 art pixels (21 window pixels at ×3) | 5.5 art pixels (16.5 at ×3) |
| Used for | The game's name, the class name | Everything else |

**The size follows the HUD's scale**, so text keeps its place on the panels at every window size. The atlases are drawn again only when *k* changes, which happens when the window is resized across a whole-number boundary.

**The font is Windows' own.** It comes from the system font collection and is never shipped or committed. If Segoe UI is missing, the system's message font is used instead (the face Windows draws message boxes in), and failing that the collection's first family; the debugger's output says which.

**The glyph set** is printable ASCII (U+0020–U+007E) and **±**. A character outside it is drawn as **?**.

**Layout is one line, left to right.** The pen starts at a baseline point; each glyph is placed at the pen's position rounded to a whole window pixel, and the pen moves on by the glyph's advance plus the font's kerning for the pair, both in fractional pixels. There is no wrapping, no shaping and no right-to-left text: every string on the HUD is a short Latin label. Right-aligned text is measured first and placed by its advance.

---

## 7. Colours and art — *proposed*

**Apollo only, and opaque.** The sample screen's panels are translucent glass. The opacity rule (`Design.md`, "Opacity") turned them into **opaque dark panels with a lit edge**. *2026-12-13: both rules are lifted (ADR-025); the panels stay opaque as built until they are redrawn. The same day the palette became VGA's default 256 colours (ADR-027): the colours below are the Apollo ones the HUD was designed in, and `Tools/ArtGen/Vga.lua` gives what each became (`#10141f` is `#141414`, `#4f8fba` is `#007dff`, `#253a5e` is `#003971`, `#ebede9` is `#e3e3e3`, `#c7cfcc` is `#cacaca`, `#819796` is `#929292`).* fill `#10141f`, a top and left edge lit in `#4f8fba`, a bottom and right edge in shade `#253a5e`, rounded corners. The top bar is `#10141f` with a `#3c5e8b` and `#4f8fba` rule along its bottom edge and a `#151d28` line under it. Text is in the three lightest neutrals: `#ebede9` for values, `#c7cfcc` for labels, `#819796` for muted ones.

**Text is the one thing that is not opaque**: a glyph's edge is blended over the panel at its coverage. That blending happens on screen; nothing translucent is in the art.

**The art is one file, [`Art/UI/UI-Hud.aseprite`](../Art/UI/UI-Hud.aseprite)**, 48 × 32 with one frame, each piece addressed by a slice of its name (`Design.md`, "UI art"):

| Slice | Size | Drawn as |
|---|---|---|
| `Panel` | 7 × 7, centre 1 × 1 | Nine-slice: the ship panel |
| `TopBar` | 1 × 16 | One column, stretched across the window |
| `MinimapFrame` | 11 × 11, centre 3 × 3 | Nine-slice, open in the middle |
| `Well` | 3 × 3, centre 1 × 1 | Nine-slice: the bars' tracks and the portrait's backing |
| `HullFill`, `ShieldFill` | 1 × 3 | One column, stretched to the fill's length |
| `Separator` | 1 × 10 | As drawn |
| `Marker` | 4 × 4 | As drawn |
| `BlipOwn` | 3 × 3 | As drawn |
| `BlipAlly`, `BlipOther` | 2 × 2 | As drawn |
| `Emblem` | 13 × 11 | As drawn: the Starbase's chevron |

A nine-slice draws its corners as drawn, stretches its edges along one axis and its centre along both, always by whole art pixels.

---

## 8. What the HUD reads, and how often — *proposed*

**It is rebuilt every rendered frame**, from what the frame draws, so it never shows a ship where the scene does not.

| Shows | Read from | Changes |
|---|---|---|
| Session clock | The client's tick count | Once a second |
| Delay | F8's setting, handed over when it changes | On F8 |
| Hull and shield | The own ship's newest snapshot | 20 times a second, with the snapshots |
| Ship class, faction | The own ship's newest snapshot | On respawn |
| Own ship on the map | Where the frame draws it (predicted) | Every frame |
| Other ships on the map | The delayed timeline, as the frame draws them | Every frame |
| View outline | The camera and the view size the frame uses | Every frame |
| Map ground | The stations and the zone | When the map moves by a cell |

At the start position on a 1920 × 1080 window, a frame's HUD is **327 rectangles**: 247 for the art and the map, and the rest glyphs. The overlay pass holds up to `MAX_OVERLAYS_PER_FRAME` (8192). ADR-021 says how those were measured.

---

## 9. Done means — *proposed*

On the owner's machine, built through the solution and run:

1. The top bar, the minimap and the ship panel sit in their corners at 1920 × 1080 and in a window of any other size, crisp, at ×3 at 1080p, and **do not move or change size with the mouse wheel**.
2. The text is smooth, legible and inside its panels. If Segoe UI were missing it would still draw, in another face.
3. F8 changes the delay in the top bar and in the window title together; the clock counts up.
4. The minimap shows the stations and the safe zone with its green edge round the Starbase. The Frigate's plus moves across it, the drones show as red blips when sensed, and the view's outline grows as the player zooms out.
5. The hull and shield bars fall as the Frigate takes hits, show 0 while it is lost, and fill again on respawn.
6. The checkers pass, and every test suite runs and passes.

---

## 10. Mining: the ore, the Miners panel and the belt on the map — *proposed; built in [ADR-030](ADR/ADR-030-hud-mining.md)*

MVP 4 ([`MVP-Mining.md`](MVP-Mining.md) §6) gives the HUD three more things the sample screen has a place for.

**The ore readout.** In the top bar after the sector label, behind a separator: an ore icon and **`Ore 1 240`**, the stockpile with its thousands set apart by a space. It appears with the first stockpile the server sends.

**The Miners panel.** Bottom right, 4 art pixels left of the ship panel and as tall as it with two Miners: a `Miners` heading with `HULL` and `HOLD` over the columns, and **one row a Miner**, in the order of their berths. A row shows the Miner's state (`Docked`, `To rock`, `Mining`, `Hauling`, or `Destroyed 12 s` counting down to its return), a hull bar, and its hold as a gold bar out of `MINER_CAPACITY`. A working Miner's state is in the brightest text, a docked one's in the softer, a destroyed one's muted. **A selected Miner's row is highlighted** with a cyan-rimmed band, as the sample screen marks its selected fleet card, and clicking a row selects that Miner as clicking the ship does.

**The minimap** adds the belt's rocks as grey dots, 3, 2 or 1 cells across for a Large, Medium or Small rock; the player's own Miners as small blips in their faction's colour; and a light ring round each selected one.

**A click on any panel stays on the HUD**: it is not passed to the world behind it.

New slices in `Art/UI/UI-Hud.aseprite`, drawn by `Tools/ArtGen/Hud.py`:

| Slice | Size | Drawn |
|---|---|---|
| `OreIcon` | 7 × 6 | As drawn: a rock with an ore vein |
| `HoldFill` | 1 × 3 | One column, stretched to the fill's length |
| `Highlight` | 3 × 3 | Nine-slice, over the selected row |
| `BlipMiner` | 2 × 2 | As drawn, in the faction's ramp |
| `BlipSelected` | 4 × 4 | As drawn, round a selected Miner's blip |

With the belt, two Miners, a stockpile and one Miner selected, a frame's HUD at the start position on a 1920 × 1080 window is **436 rectangles**, up from §8's 327. ADR-030 says how that was measured.
