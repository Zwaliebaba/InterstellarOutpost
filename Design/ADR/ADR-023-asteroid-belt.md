# ADR-023 — The asteroid belt: rocks placed by their entry, circles that block and push, and shots that stop on rocks

**Status:** accepted, 2026-12-13. Step 2 of MVP 4 ([`MVP-Mining.md`](../MVP-Mining.md) §3, §7, §9). Built on ADR-010's snapshot and events, ADR-011's "steers straight and slides", ADR-013's prediction, ADR-014's effects and ADR-017's safe zone. Rocks are kept in a `BeltState` that this step can encode and decode; wiring that into step 1's universe store was left to the merge, which has been done ("The merge with step 1", below).

## Context

`MVP-Mining.md` §3 settles what the belt is: rocks that every player is sent, drifting at `BELT_DRIFT_TILES_PER_SECOND` along a straight band 24 × 6 tiles, refilled every 20 s up to 20, Large → Medium → Small by ore left, blocking ships with a circle sized to the art and pushing a ship they drift into. It leaves these to the step:

- where the band is, under two placement tests (a clear haul line to the dock from every point of it, and clear of every footprint and the safe zone);
- how a circle blocks the square ships, and how the push works;
- what the rock radii are, measured from the art;
- which timeline the client draws rocks on, so they don't jitter against ships;
- what a shot does when it meets a rock, which §3 doesn't say;
- the records on the wire.

## Decision

### The belt's place

**`MVP_BELT` (`GameCommon/AsteroidBelt.h`): upstream point (34, −3), drifting along +x, 24 long and 6 wide.** The band is x 34–58, y −6 to 0: beyond the station field's north-east edge (the field is [0, 48)², and −y is north-east on screen), drifting down-right on screen across the top of the view from the Starbase. A rock's across direction is the drift turned a quarter, (−d.y, d.x), so across is ±y here.

Measured with a scratch Python script (outside the repository) that samples the band and the station footprints of `STATION_PLACEMENTS`, and held by the tests named in each bullet:

- **Distance from the deck:** the band's middle (46, −3) is 25.18 tiles from the Starbase's footprint [37, 43) × [22, 28). Its nearest point is 22 tiles away.
- **The safe zone** is the Starbase's footprint grown by 12. The band's nearest point is 10 tiles outside it, and 8.74 tiles once the largest rock's radius is taken off. `TheBeltIsOutsideTheSafeZoneAndInReachOfDroneRouteB` samples the band every 0.25 tile, extended by the largest radius at both ends, with each point's corners at ±r.
- **Drone route B** (the loop (35, 3)–(45, 3)–(45, 8)–(35, 8)):
  - The band's near edge is 3 tiles from the route.
  - Its middle is 6.08 tiles from it, inside a drone's 10-tile aggro range.
  - Its farthest point, (58, −6), is 15.81 tiles from it, inside the 16-tile leash. The test checks every rock center (the band itself, every 0.25 tile) against the leash. A Large rock's edge at the far corner can sit 0.4 tile beyond it.
- **Every footprint:** the band is at least 12 tiles from the nearest footprint (the 2 × 2 at (32, 12)). `TheBandSweptByTheLargestRockKeepsClearOfEveryStation` asserts more than r + 1 at every half tile.
- **The haul line:** `EveryPointOfTheBeltHasAClearHaulLineToTheDock` samples the band every half tile. Along the straight line from each point to `SHIP_START_WORLD` (47, 25), every 0.05 tile, it puts a ship's collision square (`ShipBoundsWorld`, half side 0.4) and requires no overlap with any footprint grown by 1 tile.
  - The worst point is the band's upstream near corner (34, 0), whose line passes the Starbase's north-west corner.
  - There the square's gap to the footprint, on the larger axis, is **1.61 tiles** against the 1.4 the test needs.
  - At upstream x = 32, 33, 34 and 35 the worst gap measured 1.38, 1.49, 1.61 and 1.73. 32 fails, and 34 is the first whole tile with a margin of 0.2.

### A rock's position is a function of its entry

`RockPositionWorld(rock, tick)` is `entryWorld + BeltDriftPerTickWorld() × (tick − entryTick)`, with the tick a `double` so the client can ask between ticks. The elapsed ticks are cast to `float` once. A rock spends 240 s (14,400 ticks) in the belt, well inside a float's exact integers, so a whole tick gives the same bits whether it is passed as an integer or a double (a test holds that). The server and the client call the one function and integrate nothing frame by frame. A rock **has left** when its center passes the downstream end (`HasLeftBelt`), and the server removes it on that tick.

### Rocks block as circles

`GameCommon/RockBlocking.h/.cpp`, used by `ShipFlight::Step`, the one flight step that the server's `Fly` and the client's `ShipPrediction` both run.

- **The signature change:** `ShipFlight::Step(ThrottleInput, TurnInput, std::span<const WorldRect> _obstaclesWorld, const RockScene& _rocks = {})`. A `RockScene` is a span of rocks and the tick they are placed at. It defaults to empty, so every existing caller compiles and behaves exactly as before. The server passes `{m_belt.Rocks(), m_tick}`. The client passes the tick the server will apply the command on (below).
- **Stop and slide.** The flight step already moves along x, then along y, each clamped against axis-aligned footprints, and zeroes the speed on an axis that is blocked (ADR-011's slide). For one axis's move, a circle is met as a **rectangle**:
  - across the move, it spans the circle's diameter;
  - along the move, it spans the circle's chord at the line of the ship's square nearest the center (`CircleAsRectAlongAxis`).
  
  The ship's leading face meets that rectangle exactly where it would meet the circle. The existing clamp then handles a rock like a footprint, so a ship flying at a rock stops at its edge, and one flying at an angle slides round it as the circle's chord narrows. Tests cover a face stopping on the circle, a corner stopping on the circle, and a D14 course sliding round.
- **The push.** At the start of a step, before turning and moving, each rock that overlaps the ship pushes it along the drift by **the distance its square must travel to clear the circle** (`PushOutTiles`). That distance is a ray's exit from the circle grown by the square: a rounded square, the union of two boxes and four corner circles, which is convex, so the exit is the largest of the parts' exits. The push goes through `Displace`, so it stops at a station and never moves the ship into one. It changes neither the ship's speed nor its course, and deals no damage.
  - A ship moving away faster than the drift is never overlapped, so it is not pushed.
  - A ship upstream of a rock is not pushed and can follow it down.
  - A ship can't push a rock, and rocks are not in the ram rules.
  - Overlap means deeper than 1e-4 tile, the same contact tolerance as the footprints. A ship resting against a rock is not pushed every tick by float rounding.
- **Shots stop on rocks.** §3 did not say, so this ADR decides it: a shot stops on a rock as it does on a station, and rocks take no damage.
  - The sweep is `FirstRockEntry`, a segment against each circle. A graze doesn't count, a segment that starts inside enters at 0, and one heading away doesn't enter.
  - `LaserShots::Travel` takes the earliest of station, rock and ship. A station wins a tie with a rock, and a ship must be strictly sooner than either. That keeps the existing station-before-ship rule.
  - The shot ends with the new **`ShotEndReason::Rock`**, drawn with the Hit effect as a station hit is.
  - The client's `PredictShot` sweeps the same circles, each where it will be on the tick that part of the flight happens: the muzzle segment on the firing tick, and each tick of flight after it on the next tick.
  - The reason is that a belt a laser passes through is not a place to fight. With rocks as cover, a Miner behind a rock is shielded from a drone on the far side, which is what mining under escort wants.

### The radii, measured from the art

`Tools/BakeSprites.py`'s own reader composited frame 0 of each `Art/Environment/Asteroid-*.aseprite` from its drawn layers (`read_sprite`, `_drawn_layers`, `composite_frame`, in a scratch script). Any pixel with alpha above 0 counts as opaque, and the box round them was measured. A world circle of radius r tiles projects to an ellipse with a half-width of 16·√2·r ≈ 22.63·r pixels. The width is what the projection keeps of a circle on the ground plane, whereas the height also carries the rock's own depth. So **r = (opaque width / 2) / (16·√2)**:

| Sprite | Canvas | Opaque columns | Opaque rows | Opaque size | Opaque pixels | Middle (px) | Radius |
|---|---|---|---|---|---|---|---|
| Asteroid-Large | 64 × 64 | 6–62 | 5–58 | 57 × 54 | 2,036 | (34.5, 32) | 1.2595 → `ROCK_RADIUS_LARGE_TILES` 1.26 |
| Asteroid-Medium | 48 × 48 | 3–41 | 9–41 | 39 × 33 | 1,010 | (22.5, 25.5) | 0.8618 → `ROCK_RADIUS_MEDIUM_TILES` 0.86 |
| Asteroid-Small | 24 × 24 | 2–19 | 3–19 | 18 × 17 | 225 | (11, 11.5) | 0.3977 → `ROCK_RADIUS_SMALL_TILES` 0.40 |

**The art** has one frame of 100 ms per Asteroid sprite, with no tags and no slices, so a rock is drawn as one still frame. `Effect-MiningSpark` is 24 × 24, with 8 frames of 80 ms under the tag `Mine_Loop`.

**The anchor.** A rock sprite is anchored at the middle of its first frame's trimmed cell, the opaque box the baker keeps (`RockAnchorPixels`), and not at the canvas center. That middle is where the rock's center projects: the Large one's is (34, 32), which a test holds against the baked sheet.

### The belt on the server

`GameLogic/BeltSimulation.h/.cpp`.

**The start.** 15 rocks (`BELT_START_ROCKS`), one in each equal stretch (1.6 tiles) of the length at a random point along it, so they are spread end to end.

**The refill.** A rock enters every `BELT_REFILL_TICKS` (1200) while the belt holds fewer than 20. It enters at the upstream end, on the tick it was due (a late `Step` catches up tick by tick).

**Placement.** A rock's size is random, a third each, and it holds that size's full ore: 300, 199 or 99. Its place across the band is random within ±(W/2 − r), so the whole rock lies in the band. Up to `BELT_PLACEMENT_TRIES` (8) places are tried for one clear of the other rocks; after that the last is taken.

**Removal.** A rock is gone when it leaves the downstream end. With the drift, a rock crosses the band in 4 min, so in steady state about 12 rocks are in it: 14,400 / 1,200. A test runs the 4 minutes a rock takes to cross and finds 11 to 13.

**`Mine(rockId, oreWanted) → oreTaken`:**
- It takes what the rock has, up to what was wanted.
- It shrinks the rock through the sizes (Medium below 200, Small below 100).
- It removes the rock at 0.

Ids come from a counter that is never reused. Each `Step` and `Mine` adds to an event list of entered, changed and gone rocks, which `TakeEvents` empties.

**The generator** is SplitMix64, the algorithm of `SimulatedPilot` and `DelayedTransport`, not those classes, so its whole state is one `uint64`. `BeltState` holds `{rocks, nextRockId, nextRefillTick, randomState}`, and `Capture()` and `Restore()` take and set all of it. A restored belt goes on exactly as the captured one would, which a test holds over refills and removals.

**`EncodeBelt` and `DecodeBelt`** write and read a `BeltState` with `ByteWriter` and `ByteReader`:
- The header is 20 bytes: the generator as two `uint32`, the next id, the next refill tick, and the count.
- Each rock is 21 bytes: id, size, ore, entry tick and entry position.
- Decoding refuses:
  - a size out of range;
  - ore of 0, over 300, or not matching the size;
  - ids that are not strictly increasing, or not below the next id;
  - a count the remaining bytes can't hold.

**`FlightServer`:**
- **Each tick** it steps the belt right after advancing the tick, so the rocks are where that tick has them for everything that follows. Ships fly among them (`Fly`), and shots stop on them (`Fire`, `LaserShots::Step`).
- **The belt's events** are appended to every pilot's own list, so a pilot whose snapshot is not due yet keeps them.
- **Rocks go to every pilot**, with no sensor filtering (`Design.md` §1: a player knows the sector's map). A connection's first snapshot enters the whole belt as it stands. That already reflects everything that happened before, so the pilot's pending events are dropped. Every later snapshot carries the events since the one before.
- **`Belt()`** exposes the simulation, so step 3 can call `Mine`. Only tests call it today.

### The protocol

Three new sections follow `arrived` in a snapshot, each a `uint32` count and then its records:

| Record | Fields | Bytes |
|---|---|---|
| `RockEntered` | id `u32`, size `u8`, ore `u32`, entry tick `u32`, entry position 2 × `f32` | 21 |
| `RockChanged` | id `u32`, size `u8`, ore `u32` | 9 |
| `RockGone` | id `u32` | 4 |

**`RockChanged` carries the ore left**, not only the size, as §7 had it, so the client knows a rock's ore without a second record when step 5's HUD wants it. Decoding refuses a size out of range and ore that is out of range or does not match the size. `ShotEndReason` gains `Rock` (value 4).

**Applying the records.** The client applies them in one shared function, `ApplyRockRecords`: entered rocks are added (or replace the rock with that id), then changes are applied, then gone rocks removed. A rock that entered and went within one snapshot therefore leaves nothing behind.

**No version bump.** This tree has no `FLIGHT_PROTOCOL_VERSION` (`Hello` and the version arrive with step 1), so there was nothing to bump. It was to go up once when the two steps merged; it did not ("The merge with step 1", below).

### The client

**`FlightClient` keeps the rock set** from the records (`Rocks()`).

**`GameApp/RockView.h/.cpp`** is what `FlightScene` draws from. It keeps its own copy through the same `ApplyRockRecords`, so `Main.cpp` did not change. It knows where a rock was when the record that it went arrives.

**The puffs.** A rock that changes size or goes starts a puff of `Effect-MiningSpark`'s `Mine_Loop`, played once, where the rock is drawn at that moment. A rock that drifts out of the belt also puffs, which hides its disappearance at the downstream end. A rock that entered and went in one snapshot puffs too, where its entry puts it at that moment.

**The timeline: rocks are drawn on the own ship's predicted timeline**, the one ADR-013's prediction runs on:
- A command with sequence s is predicted for server tick `PredictedServerTick(snapshotTick, lastAppliedSequence, s)` = snapshotTick + (s − lastAppliedSequence), which is the tick the server will apply it on if it goes on applying one a tick.
- The prediction flies among the rocks at that tick, and `Reconcile` replays each unapplied command at the tick after the one before. So the client's flight is the server's flight among the same circles. A test runs the two side by side through drifting rocks, with 0, 1 and 7 ticks of lag, and the correction stays exactly zero.
- The scene draws rocks at `predictedTick − 1 + fraction`, the same interpolation as the own ship. A ship resting against a rock therefore stays against it on screen, frame by frame.
- Other ships are drawn on the delayed timeline, about 2 ticks behind (ADR-013). Against them a rock is off by the drift over that delay, 2 × 0.1 / 60 ≈ 0.003 tile, or 0.08 pixel at the standard zoom.

**The draw order.** `FlightScene` draws rocks with the stations and ships in ADR-002's isometric order:
- Each rock is sorted by the square round its circle.
- Each takes a draw id of its own (`0x10000000 | id`, after the stations' ids), so equal depths order stably.
- Rocks are never ramp-swapped (`rampIndex` 0).

## What changed in other tests

Away from rocks the behavior is unchanged, and every existing test passes. Two existing tests had to change, because the snapshot format grew:

- `FlightProtocolTests::ShipsEncodedOnceMakeTheSameMessage` finds the encoded ship a fixed number of bytes from the end of the message. Three empty rock counts (12 bytes) now follow, so the offset gained `- 12`.
- `FlightProtocolTests::MalformedSnapshotsAreRejected`:
  - It truncates at the end of the collisions section, which moved 12 bytes for the same reason.
  - It tested reason 4 as out of range. 4 is now `Rock`, so it tests 5.

## What this forecloses

- **The belt's coordinates are a constant.** Moving it means rerunning the placement tests, which say why each number is what it is.
- **The flight step knows the MVP belt's drift direction** (the push is along `MVP_BELT.driftDirection`). A second belt with another drift would put a direction in `RockScene`, which is a small change but a change.
- **Rocks are circles of one radius per size.** A rock whose art is not round enough for that would need a second shape and a second sweep.
- **A rock is never moved by anything but its drift**, because its position is a function of its entry. Knocking rocks about would need a different model, and a record per move.
- **A shot that hits a rock is gone.** Rocks as cover is now part of how fights in the belt play.

## Left open

- **Step 3** builds Miners, `MineOrder` and `DockOrder`. It calls `FlightServer::Belt().Mine(rockId, oreWanted)` and chooses the next rock; the belt does neither.
- **The merge** with step 1 is done; what was left open for it is settled in "The merge with step 1" below, except the two copies of the rock set.
- **Two copies of the rock set.** `FlightClient` and `FlightScene`'s `RockView` each keep one, built by the same function from the same records. They stay two after the merge (below).
- **Prediction across a late command.** If the server applies two commands in one tick, or none, the client's tick mapping is a tick out until the next snapshot. That is the same correction ADR-013 makes for everything else, and it is not measured here.
- **A ship pinned between a rock and a station.** `Displace` stops at the station, so the rock drifts through the ship, which takes no harm. The MVP belt is 12 tiles from any station, so this can't happen here.

## The merge with step 1 — 2026-12-13

Step 1 ([ADR-022](ADR-022-universe-store.md)) was built beside this one and merged with it. What the merge changed here:

- **The belt is kept in the universe store**, as `Universe.dat`'s `BELT` section after `DRON`, holding `EncodeBelt`'s bytes. `FlightServer::Capture()` includes `Belt().Capture()`, and `FlightServer::Restore()` calls `Belt().Restore()`. Step 1's server keeps its tick and restores it, so the rocks' `entryTick` and the `nextRefillTick` need no rebasing. A test holds that a restored server's rocks are where the original's are at every tick, for 2,500 ticks through two refills and rocks drifting out, and that the two refill on the same ticks.
- **`DecodeBelt` also refuses an entry point that is not finite**, so the section is read with the checks `DecodeUniverse` applies to every other float. `DecodeUniverse` refuses a rock that enters after the universe's tick.
- **The whole belt goes in the first snapshot after a player's `Hello`.** A pilot exists only once its `Hello` is read (ADR-022), so "a connection's first snapshot" above is now the first after the `Hello`; a connection still waiting for it is sent nothing. **After `Restore`**, each connected player's `beltSent` is cleared and their pending records dropped, so their next snapshot carries the restored belt whole. One test for each.
- **`FLIGHT_PROTOCOL_VERSION` stays 1.** Step 1 introduced it at 1 in this same MVP, which has not been released, so no build speaking a version 1 without rocks was ever out: the rock records and `ShotEndReason::Rock` are part of version 1, and the bump this ADR expected at the merge was not made.
- **The two copies of the rock set stay.** `RockView` must know where a rock was when the record that it went arrives, to start its puff there, and by the time `FlightScene` sees the snapshot `FlightClient::Receive` has already removed that rock from its set. Reading the client's set would mean `FlightClient` keeping the rocks each snapshot removed, and `FlightScene::Tick`, `ApplySnapshot` and `Render` each taking the client's set as an argument (a span into the client's vector cannot be held across a `Receive`), with `Main.cpp` and `RockView`'s tests following. That is not the small change it was hoped to be, for one vector of at most 20 rocks, so it was left.
- **Verified** on Linux after the merge: `410 tests, 0 failed` with g++, with clang++, and with g++ under AddressSanitizer and UndefinedBehaviorSanitizer; clang-tidy clean over the changed files; `Main.cpp`, `MeasureRun.cpp` and `FlightScene.cpp` pass a MinGW syntax check. Not built with MSVC and not run on Windows.

## Verification

All on Linux:
- The repository's portable code and every test suite, built with g++ and clang++: `359 tests, 0 failed` each.
- The same under AddressSanitizer and UndefinedBehaviorSanitizer.
- clang-tidy over every added or changed `.cpp`.
- `FlightScene.cpp`, which is Windows-only, compiled syntax-only with MinGW.

**Not built with MSVC, not run, and not looked at.** The rocks' drawing, the puffs and the anchors on screen are for the owner to check on Windows (`MVP-Mining.md` §8).
