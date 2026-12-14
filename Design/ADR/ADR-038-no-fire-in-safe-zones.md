# ADR-038 — A ship in a safe zone does not fire, the HUD says so, and the rewind cap is 500 ms

**Status:** accepted, 2026-12-13, on the owner's decisions that day. Follows [ADR-017](ADR-017-safe-zone.md)'s safe zone and [ADR-033](ADR-033-hull-boxes-and-rewound-shots.md)'s rewound shots, and amends the cap ADR-033 chose. Changes nothing on the wire.

## Context

The owner shot at drones from inside the Starbase's safe zone: its footprint grown by `SAFE_ZONE_TILES` (12), which contains `SHIP_START_WORLD`. The server applies the zone rule, that inside a safe zone nobody damages or is damaged (`CanDamage`, checked against where the shooter is on every tick the shot flies), so those shots passed through. The client does not know about the zone. Its predicted shot vanished on the drone's hull box exactly as a hit does, and no hit mark followed.

A simulation of the real client and server loop confirmed it. From 1.5 tiles inside the zone edge, 322 of 322 shots that vanished on the target did no damage. From 1.5 tiles outside, 314 of 322 did.

The same simulation, at F8's 200 ms setting (a ship about 500 ms behind the server: 200 ms out, 200 ms back and the 100 ms draw delay), showed 41 to 46 of about 80 visual hits missing with `REWIND_MAX_TICKS` at 15 (250 ms).

## Decision

1. **A ship in a safe zone does not fire** (`FlightServer::Fly`). After the ship's flight step, the gun's cooldown counts down as always, and then the ship returns before `m_shots.Fire` when `m_safeZones.InSafeZone(` its position `)`: the same place a cooling gun returns. The cooldown is not reset, so a ship leaving the zone with the trigger held fires on its first tick outside if the gun is ready. This applies to every ship that fires through `Fly`: players' ships, the drones and the Miners (a drone or Miner that stands in a zone does not fire either). Shots already in flight keep ADR-017's rule: they pass through while their shooter or their target is in a zone.
2. **The client predicts the same.** `ShipPrediction` takes the sector's `SafeZones` as a constructor parameter (default none, so a prediction built without zones fires as before), and `Step` refuses to fire when the position after the step is inside one, before the cooldown is reset, in the order the server uses. `Reconcile` replays through `Step`, so it agrees. `FlightScene` builds every prediction with `MvpSafeZones()`, which is also what `FlightServer` defaults to.
3. **One geometry.** `SafeZones` and `MvpSafeZones()` move from `GameLogic` to `GameCommon`, with their tests, so the client and the server read the same code. `GameApp` may not reference `GameLogic`.
4. **The HUD says it.** While the own ship's predicted position is inside a zone, the top bar shows **`Safe zone`** after the sector label, behind a separator ([`HUD.md`](../HUD.md) §3). `HudFrame::inSafeZone` carries it; false while the ship is lost.
5. **`REWIND_MAX_TICKS` is 30** (500 ms), so F8's 200 ms setting is rewound fully. ADR-033 carries the amendment and the history's memory.

## What this forecloses

- **Shooting out of a zone at someone outside.** The shooter's position decides, as it always did for damage; now it decides whether there is a shot at all.
- **A drone camping the zone's edge can only be fought from outside it.** A player inside cannot return its fire, and the drones' own rule (they break off against a target in a zone, ADR-017) is unchanged.
- **Client and server agree only while the zones are static data.** Both build them from the same station placements, so the prediction and the server cannot differ. If zones ever come from the server at run time (they move, or appear), the client can disagree with the server for one round trip, until a snapshot carries the change.

## Verification

Tests on Linux (g++ and clang++): the server holds fire in a zone and fires on the first tick outside; the prediction refuses inside and fires outside, and agrees with the server shot for shot when a ship flies out of a zone with the trigger held; the HUD adds the label and its separator only when `inSafeZone`. **Not built with MSVC, not run on Windows, and not looked at**: whether the label reads well in the top bar is the owner's check.
