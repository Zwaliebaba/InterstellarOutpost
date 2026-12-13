# ADR-017 — The safe zone round the Starbase

**Status:** accepted, 2026-12-13. Step 4 of MVP 3 ([`MVP-Network.md`](../MVP-Network.md) §4), on the owner's answers of the same day (§0 items 7 and 8: a safe zone starting at 12 tiles, PvP elsewhere). Replaces MVP-Combat §0's third decision ("the field is one PvE zone") and ADR-012's "the sector is PvE". Builds on ADR-011's drone routes and ADR-012's zone rule.

## Context

ADR-012 gave `FlightServer` one `ZoneKind` for the whole sector, PvE, because PvP needs a second human. MVP 3 puts many pilots in the sector, so the rule has to be a place: a refuge round the Starbase where a pilot arrives and returns in safety, and PvP everywhere else. It touches the server's rules and three placements: the zone's shape, where a ship arrives, and where the drones patrol.

## Decision

- **A safe zone is a station's footprint grown by `SAFE_ZONE_TILES` (12).** A point is inside when its Euclidean distance from the footprint rectangle is 12 or less: 0 anywhere inside the rectangle, so the zone has rounded corners and its edge is included. `SafeZones` (`GameLogic`) holds a sector's list of footprints and answers `InSafeZone(WorldVector)`; `MvpSafeZones()` builds the MVP's one from the Starbase's entry in `STATION_PLACEMENTS`, found by `STARBASE_SPRITE_PATH`, which the table's own entry uses too, so its numbers are written once. It spans x 25–55 and y 10–40 along the middle of each side, and runs 7 tiles past the field's east edge.
- **The rule: nobody inside a safe zone damages or is damaged.** `Combatant` gains `inSafeZone`, and `CanDamage` returns false when the attacker's or the target's is set; otherwise the `ZoneKind` rule is unchanged. A ship inside cannot fire out of safety, and one just inside the edge cannot be sheltered behind.
- **Where a ship stands is its centre, now.** `FlightServer::Standing(ship)` is the ship's `Combatant` with `inSafeZone` set from the centre of its flight state at the moment it is asked, and every use goes through it.
  - **A target** is read where the shot sweeps it: `ShotTargets()` is taken from the ships where they stand at the start of the tick's flying, as the sweep already assumed.
  - **A shooter**, for a shot in flight, is read from the same list: `LaserShots::Step` replaces the shot's stored `Combatant` with the shooter's in the scene while the shooter is still there. A ship that fires from outside and has flown in by the time its shot arrives does no damage. A shooter already destroyed keeps the standing it fired with.
  - **A shot fired this tick** (`Fly`) takes the shooter's standing after the tick's flight step, where it has just flown to, since the scene's list was taken before the flying.
  - **A ram** reads both ships' centres after the tick's flying, in `ResolveRams`.
- **Shots and rams follow from it.** A shot sweeps through a ship it cannot damage, and two ships that cannot damage each other pass through each other: both were already true through `CanDamage`, and `FlightServerTests` now verifies them with a safe zone.
- **`FlightServer` is PvP by default, with the MVP's safe zones.** The constructor keeps `ZoneKind` and gains a third parameter, the `SafeZones`, which tests use to set up a fight (`SafeZones{}`, none) or a small zone of their own. Nothing else about the sector changes: with one human against the drones, nothing outside the zone differs from MVP 2.
- **Drones respect it,** in `ChooseOrder`, at the place of the leash test. A patrolling drone looks for targets through `CanDamage`, which turns down a player inside a zone. An attacking drone breaks off when its target stands in a zone, as it does when the target passes the leash, and goes back to the patrol point nearest it.
- **The start point moves inside the zone.** `SHIP_START_WORLD` was (24, 24), 13.0 tiles from the Starbase's footprint and so just outside. It is (47, 25): beside the deck's east face and facing +y as before, with nothing ahead of it.
- **Two drone routes move out of the zone.** Route B was x 37–45, y 6–18, and route C x 36–44, y 32–42. Both passed 4.0 tiles from the deck. They are now x 35–45 with y 3–8 and y 42–47, 10 × 5 loops. Routes A and D are untouched. Every route keeps `DroneRoutes.h`'s rules: at least 3 tiles off every footprint and more than `DRONE_AGGRO_TILES` (10) from the start.
- **Nothing marks the edge.** HUD and UI are out of this slice. The player learns where the zone ends when the drones stop shooting.

### Measured clearances

All by a throwaway script over the placement table, sampling each route leg at every 1 % (101 points a leg, corners included) and taking the Euclidean distance to each footprint rectangle. `SafeZonesTests` repeats the three that are rules, with the same sampling.

| | To the Starbase's footprint | To the nearest footprint | To `SHIP_START_WORLD` |
|---|---|---|---|
| Start point | 4.0 | 11.0 (Defenseplatform1); its square's corners 3.6 from the Starbase | |
| Route A | 22.1 | 3.6 | 32.6 |
| Route B | 14.0 | 4.1 (City) | 17.1 |
| Route C | 14.0 | 7.8 | 17.1 |
| Route D | 22.1 | 3.0 | 32.6 |

The two moved routes are 14.0 from the footprint, 2.0 beyond the zone's edge and over the one tile the rule asks for. Both are 17.1 from the start, against 10 for `DRONE_AGGRO_TILES`. Routes A and D are what they were: ADR-011 measured 3.6 and 3.0.

## What changed in other tests

- **FlightServerTests.** The fights, rams and drone attacks the tests set up all happen in an open sector, and the player now starts in a safe zone, so they pass `ZoneKind::PvP` with `SafeZones{}` (the PvE-by-default test of allies passes `PvE` with none). `NEAR_PATROL` and the patrol of the drone test were fixed coordinates at the old start; they are now offsets from `SHIP_START_WORLD`. No assertion was changed.
- **PresentationTests, `AllTheWayOutFromTheCenterTheWholeFieldIsInView`.** It centred the view on `SHIP_START_WORLD`, which was the field's centre. It now centres on the field's centre, which is what its name says. **The consequence for play is real and not fixed here:** the view is centred on the ship, so from the new start, at full zoom-out, the far (west) side of the field is not in view.

## What this forecloses, and what is left open

- A zone is a footprint grown by a distance. A zone of another shape, or one that differs in size by station, would need `SafeZones` to carry them; it takes a list, so more than one is not new.
- The rule is read from the ship's centre. A ship whose square straddles the edge counts as wherever its centre is. A shot that starts outside and ends inside is judged by the shooter and the target, not by the shot.
- A drone that is itself inside a zone, as a respawned one on a route through it would be, cannot hurt anyone; the routes keep clear of it, and that is all that guarantees it.
- A drone that has just broken off stays near the edge until it reaches its patrol: nothing makes it return faster.
- Nothing is drawn at the edge (MVP-Network §4).
- Not run or looked at: the game is Windows-only, and this was built and tested in a Linux harness. The start point's look beside the Starbase, and what the camera shows from it, are the owner's to see.
