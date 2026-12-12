# Interstellar Outpost — Design

What the game *is*. [`AGENTS.md`](../AGENTS.md) says how the code is written; this file says what is built. It records only what the owner has decided. Anything not written here is still open, and a task that depends on it asks the owner first.

Each decision carries the date it was taken. To change one, edit it here and give the new date. Don't let code drift away from it.

---

## 1. Settled

### Foundations

| Decision | Detail | Decided |
|---|---|---|
| Setting | A space game. | before 2026-12-12 |
| Projection | Isometric. | before 2026-12-12 |
| Art | Pixel art. | before 2026-12-12 |
| Play space | **Space only.** There are no planet-surface maps. | 2026-12-12 |

### Factions

| Decision | Detail | Decided |
|---|---|---|
| Faction count | **8** faction colours. | 2026-12-12 |
| Team colour | **Recoloured at runtime.** Each sprite is drawn once, with a marked colour ramp that the game swaps per faction. Hand-drawn colour variants are not made. | 2026-12-12 |
| Recoloured region | The **whole hull**: the grey hull ramp becomes the faction ramp, as in the `Directional-*` sheets. | 2026-12-12 |
| Aliens | An **enemy faction**, not neutral fauna. They need the same range of states as other factions' units. | 2026-12-12 |

### Geometry and presentation

| Decision | Detail | Decided |
|---|---|---|
| Isometric tile | 2:1, **32 × 16 pixels**. Station footprints snap to this grid. | 2026-12-12 |
| Ship facings | **8 directions**, matching the existing ship art. Changed from 16 on the same day. | 2026-12-12 |
| Internal resolution | **640 × 360**, scaled by a whole number to the window (×3 at 1920 × 1080). Sprite sizes are judged at this resolution. | 2026-12-12 |

### Art in `Art/`

The art in `Art/` is the owner's own work and the owner's copyright, made in Aseprite. It is unfinished.

| Decision | Detail | Decided |
|---|---|---|
| Planet buildings | `Art/Structures` is **reworked into orbital station modules** on the 32 × 16 grid. | 2026-12-12 |
| Portrait cinematics and cover art | **Dropped:** `Slipspace`, `Cover-Test4`, `Probe-Voyager2`–`4`, `Spaceship-Carrier1`/`2`. | 2026-12-12 |
| Superseded and duplicate files | **Deleted**, not archived; git history keeps them. The owner confirms which version of each set is current before anything is deleted. | 2026-12-12 |
| Storage | `.aseprite` files stay in **plain git**. No Git LFS. | 2026-12-12 |
| First asset through the pipeline | The **Frigate**. It goes from finished art to export to on screen before the other ships are finished. | 2026-12-12 |

---

## 2. Open

These have come up and are not decided. Don't build on them until they move to §1.

- **Genre and mechanics.** Strategy, tactics, building and so on. The ship classes and the upgrade icons hint at this, but nothing is decided.
- **Single player or multiplayer.** Eight faction colours don't settle it.
- **Ship roster.** Which classes ship in the game: battleship, carrier, colony ship, cruiser, destroyer, electronic warfare, frigate, tanker, freighter, civilian, dropship.
- **Relative ship sizes.** How big each class is compared with the others, at 640 × 360.
- **Direction numbering.** `Art/Spaceships/8directiongraph` numbers the 8 directions 1–8, clockwise from SW, and the ships' `<n>Engines` tags follow it. It is not yet confirmed as the game's numbering.
- **The eight faction ramps.** `Directional-Battleship` holds eight; each replaces grey steps `#202e37`–`#c7cfcc` and keeps `#151d28` and `#ebede9`. `Directional-Frigate`'s second colouring differs from the battleship's mauve ramp. At game size, grey and blue-grey are hard to tell apart, and so are terracotta and orange. Six of the eight ramps use colours from outside Apollo.
- **Do aliens rotate?** Whether alien creatures use all 8 facings or move in some other way.
- **Unit states.** Which states every unit needs, for example idle, moving, firing, damaged, destroyed, under construction.
- **Art conventions.** The name of the backdrop layer excluded on export, the pattern for animation tag names, how a sprite's ground pivot is marked, when partial transparency is allowed, and whether the palette is locked to Apollo.
