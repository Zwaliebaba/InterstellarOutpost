# ADR-028 — 64 facings

**Status:** accepted, 2026-12-13, on the owner's decision that day to migrate every ship from 16 facings to 64. Changes `Design.md`'s "Ship facings", "Direction numbering", "MVP controls" and "MVP weapon".

## Context

Ships turned through 16 facings, 22.5° apart (`Neuron::Direction`, D1 to D16). The facing is not only art. It is the ship's heading throughout:

- the simulation: flight and turning (`ShipFlight`), the order pilot, the simulated pilot, mining and lasers;
- the wire protocol;
- the universe file.

Every ship is a 3D model in `Tools/ArtGen` (Battleship, Carrier, Colonyship, Cruiser, Destroyer, Electronic Warfare, Freighter, Frigate, Miner, Probe, Tanker and the Fighter), so any number of facings can be rendered.

## Decision

- **64 directions, 5.625° apart in world space.** `Direction` runs D1 to D64: D1 = SW (world +Y), then clockwise. Every fourth is one of the 16 compass winds: D9 = W, D17 = NW, D25 = N, D33 = NE, D41 = E, D49 = SE, D57 = S. The old D<n> is the new D<4n − 3>, in code, tests and the design documents written before this.
- **The unit vectors are a table of literals**, (−sin a, cos a) to eight decimals, not computed at run time. The 16 old headings keep the float values they had, bit for bit.
- **The art:** `RenderModels.lua` renders 64 facings (`FACINGS`), with the `Idle_D<n>` and `Engine_D<n>_Start|Loop|Stop` tags and the `Pivot`/`Engine`/`Gun` slices for each. The HUD portrait moves from `Idle_D13` to `Idle_D49` (the same heading, south-east).
- **Turning: one 5.625° step a tick, the first at once** (`TURN_STEP_MS` = `TICK_MS`, at 60 ticks a second). That is 337.5° a second, and a reversal takes 32 ticks, about 0.53 s. Before, it was 22.5° every 45 ms, 500° a second, with a reversal in 0.32 s.
  - Keeping 500° a second would take about 1.5 steps a tick, so some ticks would turn two steps.
  - The order pilot, the simulated pilot and a Miner lining up on a rock turn until they face their target exactly. Turning two steps in one tick, they overshoot by one and turn back, possibly again and again.
  - One step a tick cannot overshoot. The turn is also smooth on screen: each step is one frame.
- **The 8-direction laser art:** a shot is drawn with the art direction nearest it on screen. Its 8 directions are now D1, D9, ..., D57.
- **The protocol goes to version 2**, because the facing byte now means 1 to 64.
- **The universe file goes to format version 2**, for the same reason. By `Design/MVP-Mining.md` §0, 14, an older file is refused with a message naming it, never migrated: a universe saved before this change has to be deleted.

## Measured

- **Sprites:** all 81 bake. The DDS output grows from 21,941 KiB to 56,289 KiB (the bake's own report, Debug build).
  - The Battleship, measured alone, goes from 208 frames, 147 cells and 2,160 KiB to 832 frames, 577 cells and 7,917 KiB, in a 1390 × 1458 sheet. That is far inside the 16384-pixel limit.
- **Time:** `Generate.py ships` renders the 12 ships in 4 min 48 s.
- **Generators:** `Generate.py --verify` reproduces all 53 generated sprites byte for byte.
- **Tests:** 430 of 430 pass. Ten needed changing:
  - **Step size (eight).** They named one step as four (D1 to D5) or assumed 16 values. Those are a wrap-around, a tap, the turn and reversal timing, the facing range in the protocol and in the universe file, the laser art index, and degrees per step.
  - **Drone patrol.** After a restore, it checked where the drone stood 3 s later. With the new turning rhythm, the drone is back within 0.08 tiles of its start at that moment, so the test now checks the furthest it gets.
  - **Miner.** It checked the Miner's facing toward a drifting rock one tick after cutting began. At 5.625° the bearing can cross into the next step in that tick, so the test now allows one step.
- **In the game:** the game was run on a fresh universe. The ships, drones and Miners fly at the new facings, and holding the turn key turns the player's ship in fine steps. The old universe file was refused with its message.

## What this forecloses

- **Hand-drawn ships cost four times as many drawings.** A ship that is not a model needs 64 facings drawn, or it cannot be flown.
- **Ship sprites take about 2.6 times the texture memory** they took at 16 facings.
- **The turn is slower** than at 16 facings, as above. Turning faster means either more than one step a tick, which brings back the pilots' overshoot unless they learn to slow down, or a higher tick rate.
