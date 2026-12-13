# ADR-030 — The HUD for mining: the ore readout, the Miners panel, rocks and Miners on the minimap, and each Miner's slot on the wire

**Status:** accepted, 2026-12-13. Step 5 of MVP 4 ([`MVP-Mining.md`](../MVP-Mining.md) §6, §9). Built on ADR-021's overlay pass and DirectWrite text, ADR-018's faction ramps, ADR-023's belt and ADR-024's Miners and stockpile. The design is [`HUD.md`](../HUD.md) §10. Step 4's selection is read, not built here: the HUD answers which of its pixels a click lands on and which Miner's row it is, and step 4's `FlightScene::HudClaimsClick` acts on that.

## Context

`MVP-Mining.md` §6 asks for three additions to ADR-021's HUD, as far as the sample screen goes: an ore readout in the top bar, a Miners panel beside the ship panel with one row per Miner, and the belt's rocks, the Miners and the selection on the minimap. ADR-024 left two gaps in the way:

- **A destroyed Miner's countdown is not on the wire.** `OwnMiners()` holds only the Miners in the sector, so a destroyed one has no record, and its row could neither say `Destroyed 12 s` nor keep its place.
- **`Hud.cpp` did not know a Miner**: its ship-class helpers read one as a Frigate.

And the step had to decide how thousands are set apart, where the panel sits and what its columns are, how big a rock is on a map of 16-tile cells, how a click on the HUD is kept from reaching the world, and what the new art is.

## Decision

### Each Miner's slot is in every snapshot

**`MinerSlot{shipId, respawnTicks}`**, 6 bytes, is a record of its own, and **`SectorSnapshot::minerSlots`** carries one for each of the player's `MINERS_PER_PLAYER` Miners, in berth order, in every snapshot: the count (`u32`) and the records, after the rocks that are gone.

- `shipId` is the Miner's entity id, or **0 while it is destroyed**; `respawnTicks` is then how many ticks from the snapshot's tick until it is back at its berth, and 0 otherwise. A slot with both set, or a countdown past `MINER_RESPAWN_TICKS` (900, which fits the `u16`), or more slots than `MINERS_PER_PLAYER`, fails to decode.
- **In the snapshot rather than a message of its own**: the rows keep the berths' order across a respawn, which gives the Miner a new entity id, and a destroyed Miner's row comes and goes with the snapshot that stops sensing it, with no second message to fall out of step with. A message kind would also have been one more beside step 4's `OrderRequest`, built at the same time.
- **The cost is 16 bytes a snapshot** for two Miners (4 for the count, 6 a slot), **320 bytes a second a player** at 20 snapshots a second. That is arithmetic from the encoding, which `MinerSlotsAreSixBytesEachAndStrict` pins; `--measure` was not rerun.
- **`FLIGHT_PROTOCOL_VERSION` stays 1**, as it has through steps 1 to 3: the field is part of version 1 of an unreleased MVP. The edit is additive: no field before it moved.

`FlightClient::MinerSlots()` keeps the newest snapshot's slots. `MinerRows(slots, ships)` (`GameApp/MinerPanel.h`) turns them into the panel's rows, reading each live Miner's hull, cargo and `MinerPhase` from its `SensedShip`.

### The top bar: `Ore 1 240`, thousands set apart with a space

**After the sector label**, once the client has its first `Stockpile`: a separator, the ore icon and `FormatOre(ore)`, which is `Ore` and the digits in **groups of three set apart with a plain space** (`Ore 1 240`, `Ore 4 294 967 295`). A space rather than a comma or a point, because either of those means the decimal sign somewhere, and a space reads the same in every locale; it is the plain U+0020 because the HUD's face is not guaranteed a narrow no-break space. Before the first `Stockpile` the readout is not drawn, not drawn as 0.

### The Miners panel

**Bottom right, to the left of the ship panel, 4 art pixels from it, on the same bottom margin.** At 1920 × 1080 (×3) it is at x 1032, y 912, 384 × 156 screen pixels; the ship panel starts at x 1428. In a 1366 × 768 window (×2) it is at x 774, y 656. These are `LayoutMinerPanel`'s results, checked in `MinerPanelTests`.

| | Art pixels |
|---|---|
| Panel | 128 wide; 24 + 12 a row + 4 high (52 for two Miners); not drawn with no rows |
| Heading `Miners`, labels `HULL` and `HOLD` | On the line 15 down; the heading 6 in, the labels over their bars |
| Row *i* | A band 3 in from each side (122 wide), 11 high, from 21 + 12*i* down |
| State | 6 in, on the line 4 below the row's bars |
| Hull bar | A 30 × 5 track at 56 in, 24 + 12*i* down; its fill rounds as the ship panel's does |
| Hold bar | The same at 92 in; its fill is `cargo · 28 / MINER_CAPACITY` rounded up, so one ore shows |

- **One row per slot, in berth order**: `Docked`, `To rock`, `Mining`, `Hauling` from the Miner's phase, and `Destroyed 12 s` with the seconds rounded up. A slot whose Miner the snapshot does not carry reads `Docked` with empty bars, which only happens between the slot and the ship reaching the client.
- **The state's colour says whether it is working**: at work in `#e3e3e3`, docked in `#cacaca`, destroyed in `#929292`, the three text neutrals ADR-021 already uses (Apollo `#ebede9`, `#c7cfcc` and `#819796`, converted by ADR-027).
- **A selected row is highlighted** with the `Highlight` nine-slice over its band: a cyan `#00beff` rim round the deepest navy `#002041`, the sample screen's selected fleet card (drawn in Apollo `#73bed3` and `#172038`).
- **The layout and the hit test are pure functions** (`LayoutMinerPanel`, `MinerRowAt`), tested without a device; drawing goes through ADR-021's `OverlayBatch` like the rest of the HUD.

### The minimap

- **Rocks are solid dots in the rocks' lit grey `#b6b6b6` (Apollo `#a8b5b2`, as converted)**, drawn over the ground and under the view's outline, cut off at the map's edge. **A dot's side in cells is its sprite's size divided by the 16-tile cell, rounded down**: Large 3, Medium 2, Small 1 (`RockDotCells`), from the sprites' 57 × 54, 39 × 33 and 18 × 17 pixels at 32 pixels a tile. They are read from where the frame draws the belt.
- **The player's own Miners are `BlipMiner`**, a 2 × 2 blip drawn in the faction's ramp, so they read as the player's beside the Frigate's plus and apart from the other ships' blips.
- **A selected Miner gets `BlipSelected`**, a 4 × 4 ring in `#e3e3e3` round its blip.

### Clicks on the HUD

**`Hud::HitTest(point)`** is true on the pixels the last `Build` covered: the top bar, the minimap, the ship panel and the Miners panel. **`Hud::MinerShipAt(point)`** is the ship id of the Miners-panel row under the point, and nothing for a point on no row or on a destroyed Miner's row. `FlightScene::HudClaimsClick` (ADR-029) asks the first to keep the click from the world and the second to select, through `Selection::Click`; the selection reaches the HUD as `HudFrame::selectedShipIds`, which draws the row's highlight and the minimap's ring.

### Ship classes

`FullHullPoints`, `FullShieldPoints` and `ShipClassName` are switches over `ShipClass` with a case for each class and no `default`, the Miner's being `MINER_HULL`, `MINER_SHIELD` and `Miner`. The panel's bars use the first; the ship panel still only shows the own ship, which is never a Miner.

### The art

Five pieces join `Art/UI/UI-Hud.aseprite`. They are opaque and in VGA colours, like the panels they sit on: the owner lifted the opacity rule and made VGA's 256 colours the palette the same day (ADR-025, ADR-027), and the HUD stays opaque until its panels are redrawn (`HUD.md` §7). They were drawn in Apollo, and `Hud.py` now draws each as the VGA colour `Vga.lua` gives it; the Apollo colour is named beside it below. `BlipMiner` is drawn in `#cacaca` (Apollo `#c7cfcc`), the lightest of the four hull steps the faction recolour reserves (`HULL_RAMP`, step 3), so that it takes the faction's ramp.

| Slice | Size | Drawn |
|---|---|---|
| `OreIcon` | 7 × 6 | A lit rock in the rocks' greys with an ore vein in `#ffdf7d` and `#ffbe00` (Apollo `#e8c170` and `#de9e41`); as drawn |
| `HoldFill` | 1 × 3 | Ore gold, `#ffdf7d` `#ffbe00` `#ff7d00` (Apollo `#e8c170` `#de9e41` `#be772b`); stretched along the bar like `HullFill` |
| `Highlight` | 3 × 3, centre 1 × 1 | The selected row's nine-slice |
| `BlipMiner` | 2 × 2 | `#cacaca`, ramp-swapped to the faction at draw |
| `BlipSelected` | 4 × 4 | A ring in `#e3e3e3` |

The sheet is now written by **`Tools/ArtGen/Hud.py`**, which writes the `.aseprite` with the Python standard library and no Aseprite; with the five pieces left out it writes the owner's VGA conversion of the sheet (master's `UI-Hud.aseprite`) byte for byte, laid out as Aseprite saved it, and two runs write the same bytes. The bake packs the HUD in one 48 × 23 cell (it was 46 × 23); `BakeSprites.py --check` reports `82 of 82 sprites checked`.

### What it costs

At 1920 × 1080, at the start position with four other ships sensed, two docked Miners, a fresh belt of 15 rocks, a stockpile of 1 240 and one Miner selected, **a frame's HUD is 436 rectangles, up from 327** (113 of them glyphs), against `MAX_OVERLAYS_PER_FRAME`'s 8 192, and **`Hud::Build` takes 0.148 ms** (mean of 1 000 builds). Measured on Linux with a scratch program outside the repository, linked against the portable objects and the baked sidecar, with g++ at `-O0` and a stand-in font of one rectangle for each character but the space. That the real text adds the same count assumes DirectWrite gives one rectangle for each visible glyph and none for a space, as ADR-021's glyph atlas does; it was not measured on Windows.

## What this forecloses

- **The client learns a destroyed Miner's countdown from the server**, not by counting from the `ShipDestroyed` it saw. A Miner it never saw destroyed (one destroyed while the player was away) still reads right.
- **A player's Miners are a fixed set of slots.** Buying, losing for good or a varying number of Miners would change `MinerSlot`'s meaning, not only its count.
- **Thousands are set apart with a space everywhere the HUD shows a count.** A locale's own separator would be a later decision.

## Left open

- **What a click on the HUD's other panels does.** They swallow it and do nothing; the minimap does not move the view.
- **Many Miners.** The panel grows a row at a time upward and has no scrolling; at two it does not need any.
- **The rocks on the minimap are those the frame draws**, which is the whole belt: rocks go to every pilot with no sensor filtering (ADR-023), so the map shows rocks no ship of the player's can see. *Settled 2026-12-13 by the owner: the map keeps the whole belt ([ADR-031](ADR-031-miner-visibility-and-ramming.md)).*
- **Gamma and the text's width** are as ADR-021 leaves them. The columns were checked in a preview drawn with a stand-in face, not with DirectWrite and Segoe UI, so whether `To rock` and `Destroyed 12 s` clear the hull bar at 56 is for the owner's machine to show.

## Verification

All on Linux:

- The portable code and every test suite with g++ and with clang++: `448 tests, 0 failed` each, from 430. With g++ under AddressSanitizer and UndefinedBehaviorSanitizer: `448 tests, 0 failed`, with no sanitizer report. The new tests cover the slots' encoding, decoding and rejection, the server filling them, the client keeping them, the rows, their text, the layout at three window sizes, the hit test, the ore format, the rock dots, the Miners on the map and the selected row.
- clang-tidy over every added or changed `.cpp` that builds on Linux; `Build/CheckFormat.py` and `Build/CheckProjectFiles.py` clean.
- `FlightScene.cpp` and `Main.cpp`, which are Windows-only, compiled syntax-only with MinGW.

**Not built with MSVC, not run, and not looked at.** The panel, the icon, the dots and the highlight on screen, and whether the labels fit their columns in Segoe UI, are for the owner to check on Windows (`MVP-Mining.md` §8).
