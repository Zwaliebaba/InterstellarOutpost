# ADR-015 — Each ship class sized to its art

**Status:** accepted, 2026-12-12, on the owner's answer that day. Changes MVP-Combat §0's first decision for the drones' stand-in, and ADR-014's "every effect is small".

## Context

MVP-Combat §0 drew the drones with the Destroyer because, at the time, its hull was about the Frigate's size (39 × 35 px against 43 × 34). So §0 gave it the Frigate's 0.8-tile collision square and the small effects. Master's `65ed58f` redrew both ships to the size ladder, and the Destroyer is now clearly the larger. Its canvas is 88 × 76 against 64 × 64. Measured from the baked `Idle_D<n>` frames, its hull is 44 × 29 px at D1 and D13 against the Frigate's 36 × 23, and 44 × 26 against 36 × 21 at D5 and D9. That is 1.22 to 1.26 times as large; at their widest facings it is 53 against 39 px, 1.36 times. With the Frigate's square, a shot that visibly touched the edge of a drone's hull could pass through it, and its explosion was drawn at the Frigate's size.

## Decision

- **A ship's collision square comes from its class:** `ShipHalfExtentTiles(ShipClass)` in `GameCommon`. The Frigate keeps `SHIP_HALF_EXTENT_TILES` (0.4). The Destroyer gets `DESTROYER_HALF_EXTENT_TILES` (0.5), 1.25 times the Frigate's, the middle of the measured ratios. The widest facing is not used: one square serves every facing, and sizing it for the widest would make the Destroyer's other facings catch shots that miss the hull.
- **`ShipFlight` carries its ship's square.** Its constructors take the half extent, the Frigate's by default, and `BoundsWorld()` gives the square where the ship is. The ship stops at stations with it, and the server sweeps shots and resolves rams against it. The client's prediction flies only the own Frigate, so its default is right.
- **Shields, explosions and arrivals come in sizes by class:** `EffectSizeName`. The Frigate's are `Small` and the Destroyer's are `Medium`. The client knows another ship's class from the delayed timeline (`SnapshotTimeline::ShipClassOf`), also for an event whose ship is no longer drawn. It knows its own ship's class from the newest snapshot. `Effect-Damage` and `Effect-Debris` have one size, and every class uses them.

## What this forecloses

- A collision square is still a square, the same at every facing. A long hull that turns would need a shape per facing; that would be a new decision, and it would touch the sweep, the rams and the station blocking together.
- Sizes are per class, not per ship. A ship that changes size (an upgrade, a fitted module) would need the size carried in the snapshot.
- The ratio is measured from the art as it is now. A redraw that changes the ladder changes `DESTROYER_HALF_EXTENT_TILES` with it.

**2026-12-13:** the Frigate was rebuilt as a 3D model (`Tools/ArtGen/Models/Frigate.lua`) at its drawn size. Measured the same way, from the `Idle_D<n>` frames, its hull is 34 × 23 px at D1 and D13 and 34 × 21 at D5 and D9 (it was 36 × 23 and 36 × 21). The Destroyer is now 1.24 to 1.29 times as large; 1.25 still sits inside that range, so neither constant changes.
