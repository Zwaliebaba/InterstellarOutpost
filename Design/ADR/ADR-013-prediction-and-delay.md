# ADR-013 — Prediction, the delayed timeline and simulated delay

**Status:** accepted, 2026-12-12. Step 4 of MVP 2 ([`MVP-Combat.md`](../MVP-Combat.md) §5 and §6). Builds on ADR-006's in-process server, ADR-010's snapshot and ADR-012's combat. Adds one field to ADR-010's snapshot; nothing in it is removed.

## Context

Until this step the client drew the server's word a tick late, and the in-process connection had no latency. So nothing showed how the game would feel over a network: W would answer a round trip after the key went down, and other ships would jump from snapshot to snapshot. MVP-Combat §5 splits the client into two timelines: the own ship flown ahead in the present, everything else drawn a little in the past. §6 adds a delay to the loopback so that both can be seen at work. This ADR records how that is built and where the text had to be made precise.

## Decision

- **Snapshots go out every `SNAPSHOT_INTERVAL_TICKS` = 3 ticks**, 20 a second, as §2 always intended. Server tests that check every tick construct the server with an interval of 1.
- **The snapshot gains `ownLaserCooldownTicks`** (one byte, clamped to 255), after `ownShip`. Without it the client could replay the ship's flight but not its gun, and would guess wrong about which command fires.
- **`FlightClient` keeps every command it sent** until a snapshot's `lastAppliedSequence` reaches it.
- **`ShipPrediction` (`GameApp`) flies the own ship** with the server's own `ShipFlight::Step` and the same gun rule as `FlightServer::Fly`: fly, count the gun down, then fire if the trigger is held and the gun is ready.
  - **On each snapshot** it takes the server's state and gun, and replays the unapplied commands on top of them.
  - **The difference is not drawn as a jump.** Both ends of the tick interpolation move by it, and an offset of the opposite sign holds the drawn ship where it was. The offset shrinks linearly to nothing over `PREDICTION_BLEND_MS` from the last correction. If the offset reaches `PREDICTION_SNAP_TILES` it is dropped, so the ship snaps.
  - **A new ship has nothing to blend from.** On the first snapshot, and on every arrival after destruction, the prediction starts from the server's state with no offset. Before the first snapshot it flies from `SHIP_START_WORLD`.
  - Only flight and the gun are predicted: never rams, damage or other ships (§5).
- **Own shots are predicted** (`PredictedShot`). When the predicted gun fires, the client works out the shot's whole line at once: out to the end of its life, or to the first station it enters. It is swept from the ship, not the muzzle, as the server sweeps it. `FirstEntry` moved from `GameLogic/LaserShots` to `GameCommon/SegmentSweep` so that both sides can use it.
  - **Matching.** A predicted shot is matched to the server's `ShotFired` by the command sequence that fired it, when the shooter is the own ship. The ship just lost counts as the own ship too.
  - **A shot the server fired and the client did not predict** is drawn on the delayed timeline like anyone else's. This happens when the server repeats a late command (below).
  - **A predicted shot the server did not fire** is dropped once a snapshot says its command has been applied.
  - **Hits.** The client plays the hit of a predicted shot on a station itself. A predicted shot that enters the square of an enemy ship, as drawn, is hidden for the eye. When the server says an own shot struck a ship, the predicted shot stops, and the hit plays on the delayed timeline at the server's position, which is where the struck ship is drawn.
- **`SnapshotTimeline` (`GameApp`) holds everything else.** It keeps the snapshots' ships, less the own ship, and their events.
  - **The clock.** The first snapshot sets an estimate of the server's tick. It moves on a tick with every client tick, and eases a tenth of the way toward each newer snapshot's tick. If it is more than `INTERPOLATION_DELAY_TICKS` off, it is reset to that tick instead; this happens when the debug delay changes. Other ships are drawn at that estimate, less one tick (as the own ship is drawn, between its last two ticks), less `INTERPOLATION_DELAY_TICKS` (6, from `INTERPOLATION_DELAY_MS`), plus the fraction of the frame's tick.
  - **Interpolation.** A ship is drawn between the snapshots either side of that time, linearly, with the earlier snapshot's facing. A ship missing from the later snapshot holds where it was. A ship only in the later snapshot is not drawn yet. Past the newest snapshot, every ship holds at the newest; nothing is extrapolated.
  - **Events** are handed out once, oldest first, when the delayed clock reaches their tick. Shots are drawn along their line at that clock; hits and muzzle flashes start when it reaches them. Snapshots the clock has passed are dropped.
- **`DelayedTransport` (`NeuronCore`)** wraps any `Transport` and holds what it *receives*: each message is stamped with its release time when a `Receive` first sees it. It is released after the set delay plus a jitter drawn evenly from 0 to the set jitter, from a SplitMix64 written into the file so that one seed gives one sequence everywhere. Messages are never reordered: one that draws a short delay waits for the one before it. Nothing is lost. §6 says "the send time"; in this process the loopback delivers at once and both ends call `Receive` every tick, so the two differ by under a tick.
- **The executable wraps both ends** of the loopback, with its own seed for each direction and a clock in milliseconds from the performance counter. **F8** cycles the one-way delay through 0, 50, 100 and 200 ms, with jitter a fifth of the delay. The window title shows the setting; `Window::SetTitle` was added to `NeuronClient` for it.

### What it measured

A scratch harness, not committed, ran the real `FlightServer` with its four drones, the two `DelayedTransport` ends, `FlightClient`, `ShipPrediction` and `PredictedShot` on Linux (g++ 13, `-O1`). It used 1200 ticks of scripted input, with the throttle, both turns and the trigger cycling, and the jitter seeds 1 and 2.

| One-way delay | Corrections | Largest | Predicted shots | Server's own shots | Matched |
|---|---|---|---|---|---|
| 0 ms | 0 | 0 | 60 | 61 | 60 |
| 50 ms | 0 | 0 | 60 | 60 | 59 |
| 100 ms | 1 | 0.058 tiles | 60 | 60 | 58 |
| 200 ms | 1 | 0.060 tiles | 59 | 60 | 57 |

At 0 ms the one server shot without a prediction was fired before the first snapshot, when the harness did not yet predict; the scene does. Under jitter, a command sometimes reaches the server after the tick it was meant for. The server then repeats the last command, as ADR-010 has it, and that shifts the gun's rhythm by a command. Those are the few unmatched shots, and the corrections, all small enough to blend.

## What this forecloses

- **The client predicts only its own flight and gun.** A ram under delay is corrected after the fact, by up to a round trip's flight (§5), and damage is never shown before the server says so.
- **Prediction is exact only between identical builds of `ShipFlight`.** The in-process client and server are one build, so at zero delay the correction is zero (a test replays the server's commands through a reference ship to show it). A remote client built differently, with a different FMA contraction (R16), would see tiny corrections, which the blend absorbs. Nothing here is a deterministic core.
- **There is one delayed clock for every other entity**, and no extrapolation. A snapshot more than `INTERPOLATION_DELAY_MS` late holds the other ships still until it arrives.
- **The server's repeat of the last command stands.** Buffering commands on the server to absorb jitter, at the price of more latency, would remove the mispredictions above, and would be a new decision.
- **Simulated delay is reliable and ordered.** Unreliable delivery belongs to the network split.
