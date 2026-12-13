# ADR-020 — Shared sensor coverage, a grid for the rams, and ships encoded once

**Status:** accepted, 2026-12-13. Step 3 of MVP 3 ([`MVP-Network.md`](../MVP-Network.md) §6). Built on ADR-016's baseline and profile, ADR-010's sensors, ADR-012's rams and ADR-017's safe zone. **Changes no behavior and nothing on the wire**: the bytes the server sends are identical before and after, which the digests below show.

## Context

ADR-016's profile of 200 sessions named where the server's tick goes. In Spread (eight factions) `UpdateSensed` was 34.6 % of the samples and `SendSnapshots`' own time a further 15.9 %; in Clustered `UpdateSensed` was 17.6 %, `FirstEntry` 13.3 % and the snapshot encoding about 21 %. `ResolveRams` with the `SafeZones::InSafeZone` and `ShipBoundsWorld` calls it makes per pair was about 11.7 % of Spread's. `Durability::HullPercent` was 7.3 % and 4.1 %.

Reading the code against that:

- Every pilot rebuilt the list of observers of their faction (`ObserversWorld`) and tested every ship against all of them, so the work was pilots × ships × observers, and the "sensed before" test searched the previous list linearly. Every event of the tick was tested against every pilot's observers in `PassOn` in the same way, on every tick and not only on snapshot ticks.
- `SendSnapshots` found each sensed ship by a linear search of the ship list (`ShipWithId`) and worked out its hull and shield percentages and the rest of its record once per pilot who senses it.
- `ResolveRams` tested every pair of ships and, for each pair, worked out both ships' standing (a safe zone test over every footprint) and both collision squares.
- Shots test every ship's square with `FirstEntry` whether or not the shot is anywhere near it.

## Decision

**Nothing was quantized, dropped or reordered.** Bytes per session per second are what ADR-016 measured, by design: how much a snapshot carries is the owner's decision (§0), and so is who counts as an ally (see "Left open").

- **`SpatialGrid`** (`GameLogic/SpatialGrid.h/.cpp`): a uniform grid built once from a list of points, for range queries. It sorts the points by cell (row, then column, then index) and answers a query with every point in a cell that the square round the query overlaps, found by two binary searches a row. It is a superset by construction and the caller does the exact test, so a result is that of testing every point. The query square is widened by 0.01 tile for float rounding.
- **Sensors.**
  - `SensorCoverage` (`SensorRange.h`): one faction's observers in a `SpatialGrid` with cells of `SENSOR_RANGE_TILES + SENSOR_HYSTERESIS_TILES` (28), built once a tick. `FlightServer` builds one per faction, the first time a tick asks (`RefreshCoverage`), from the ships as they stand after the tick's flying and rams; no ship moves between `PassOn` and `SendSnapshots`, so both use it.
  - `ReachOfContacts` gives each ship one of three reaches of a faction: `In` (within `SENSOR_RANGE_TILES` of an observer), `Hysteresis` (within the outer range of one, within the inner of none) or `Out`. It is worked out once per faction per snapshot tick and shared by every pilot of the faction.
  - `UpdateSensed(before, contacts, reach, extraObservers)` is then one pass: `In` is sensed, `Out` is not, and only `Hysteresis` asks "sensed before?", by binary search of the pilot's list (copied and sorted only if it is not sorted, which a server's never is). **The hysteresis stays per pilot**, as designed. The place a pilot's ship was lost is the one observer only that pilot has; it goes in as an extra observer, the nearer reach of the two winning. The old `UpdateSensed(before, contacts, observers)` stays, as the same thing over a coverage built on the spot.
  - Every distance test is the one written in `SensorRange.cpp` (`WithinSquared`), so all paths round alike.
  - **Events** (`PassOn`) are tested against a faction's coverage once per event and faction, not per pilot; a pilot only adds a test against their own lost place. When nothing happened in a tick, the coverage is not built.
- **Ships encoded once.** `SendSnapshots` builds each ship's `SensedShip` once per snapshot tick and encodes it once (`EncodeShip`, 26 bytes); each pilot's snapshot copies the records of what they sense, found in one pass along the ship list (a pilot's sensed ships are a subsequence of it, in order), and `Encode(snapshot, ships)` writes the message round them. `Encode(snapshot)` is now `EncodeShip` of each ship followed by the same function, so there is one writer; a test holds the two messages byte for byte. `ByteWriter` gained `WriteBytes` and `Reserve` (the message is built in one allocation). `SHIP_BYTES` in `FlightProtocol.cpp` became the public `SENSED_SHIP_BYTES`.
- **Rams** (`ResolveRams`): each ship's collision square and standing are worked out once, and a pair is tested only if the grid (cells twice the largest ship's half side) finds the second ship near the first. **The order is that of the double loop, because a push moves ships and the next pair sees where they went.** Candidates for each first ship are sorted by index, so pairs are taken as (first index, second index) ascending, exactly as before. A push is the one thing that makes the grid, built from where the ships began, wrong, so a ship whose position a push changed is *moved*: it is tried against every later ship, and every first ship tries it, from then on, and its cached square and standing are worked out again at once. A pair the grid leaves out had no overlap where both ships began and neither has moved, which is the first test the old loop made, so skipping it is not a change. (A test places a third ship exactly where only this rule finds it: a push carries B into C two grid cells away from where B began. With the rule disabled it fails.)
- **Shots**: `LaserShots::Travel` skips a ship whose square the shot's segment (the bounding box of its from and to points, widened by 0.01 tile) cannot reach, before the zone rule and `FirstEntry`. Where the box misses, the sweep finds nothing. There was no need of a grid for the stations: after the rest they are one `FirstEntry` call over 14 rectangles per shot-step.

## Proof that nothing changed

A scratch harness outside the repository (`step3/`, built like ADR-016's, g++ 13.3 `-O2 -DNDEBUG`) hashes every message the server sends to every session, in the order it sends them, with 64-bit FNV-1a: each byte of each message in turn, then a 0xFF after each message. The hash is taken in `CountingTransport::Send`. It prints the hash, the message count and the byte count, with the session and drone counts, after each `--measure` run (10 simulated seconds, the fixed seeds `MeasureRun` has). The two columns below were produced by the tree at `f74a9b1` (before) and the tree of this commit (after), the same harness on both; a second run of each gave the same hash, so a run is deterministic. **Every digest is identical:**

| Sessions | Layout | Digest before | Digest after | Messages | Bytes | Drones |
|---|---|---|---|---|---|---|
| 25 | clustered | `6d6f39d2c40e29db` | `6d6f39d2c40e29db` | 10,000 | 7,797,875 | 4 |
| 25 | spread | `abc43bc235d2a430` | `abc43bc235d2a430` | 10,000 | 1,962,940 | 4 |
| 100 | clustered | `6d4ef8cc5f3c12e9` | `6d4ef8cc5f3c12e9` | 40,000 | 107,682,600 | 4 |
| 100 | spread | `a3c2998c2ae2c7a8` | `a3c2998c2ae2c7a8` | 40,000 | 55,012,284 | 4 |
| 200 | clustered | `a9b97451f9887ac8` | `a9b97451f9887ac8` | 80,000 | 404,605,000 | 4 |
| 200 | spread | `1911cace09990260` | `1911cace09990260` | 80,000 | 286,070,739 | 4 |
| 400 | clustered | `fac608da3732db07` | `fac608da3732db07` | 160,000 | 1,597,344,556 | 4 |
| 400 | spread | `eaf1554f3bc1d4bc` | `eaf1554f3bc1d4bc` | 160,000 | 1,564,110,427 | 4 |

(The messages and bytes include the 600 warm-up ticks, which ADR-016's per-second figures leave out.) The hash was also identical after each fix on its own (sensors, then rams, then events, shots and the encoding). It covers the snapshots, which carry every ship's state and every event, so a change in who senses what, in a ram's outcome or in a shot's would show; it does not cover what a snapshot does not carry. The runs have the sessions fighting and ramming in both layouts (ADR-016 describes the destruction in Clustered), but I did not count how many pushes carried a ship into a third; the targeted unit test is what holds that path.

## Before and after

**Same machine and procedure as ADR-016's merged-tree table: Linux container, g++ 13.3 `-O2 -DNDEBUG`, 4-core Intel Xeon at 2.10 GHz, loopback, 10 simulated seconds (600 measured ticks) a run, the harness without the hash, a throwaway `main` outside the repository. Each cell is the median of three runs, taken in three batches that alternated the two builds.** `uptime` before each batch, load averages (1, 5 and 15 minutes): 6.55, 5.73, 4.62; 5.57, 5.62, 4.65; 5.17, 5.43, 4.63. **The container was busier than for ADR-016's table (which had 1.7 to 4.0), because another agent was working on it, so the absolute figures, p99 most of all, are inflated by preemption; both builds ran under the same conditions, interleaved, and the ratios are what to read.** Not the owner's machine; the owner's Release figures replace them.

| Sessions | Layout | Tick p50 / p99 µs before | Tick p50 / p99 µs after | p50 speed-up | p99 speed-up |
|---|---|---|---|---|---|
| 100 | clustered | 205.6 / 1,467.3 | 116.3 / 548.5 | 1.8 | 2.7 |
| 100 | spread | 170.5 / 1,596.4 | 81.7 / 336.4 | 2.1 | 4.7 |
| 200 | clustered | 568.8 / 5,124.4 | 307.4 / 1,786.6 | 1.9 | 2.9 |
| 200 | spread | 720.0 / 7,215.6 | 271.2 / 1,299.2 | 2.7 | 5.6 |
| 400 | clustered | 1,808.4 / 21,673.9 | 972.1 / 6,190.1 | 1.9 | 3.5 |
| 400 | spread | 3,527.0 / 46,302.1 | 984.5 / 5,065.0 | 3.6 | 9.1 |

At 400 sessions the p99 tick, 22 and 46 ms, is 6.2 and 5.1 ms: one 16.7 ms frame holds the snapshot tick of either layout. The growth with sessions is closer to linear now: Spread's median goes 82, 271, 985 µs over 100, 200, 400 sessions (3.3 and 3.6 times a doubling, against 4.4 and 4.9 before). Bytes per session per second and ships sensed per snapshot are as ADR-016 has them, to the digit, since the output is the same bytes.

## Where the time goes now

`gprof` as in ADR-016 (g++ `-O2 -DNDEBUG -pg`, 200 sessions, 10 simulated seconds, warm-up included, the whole process, sessions' own work included, one run each; instrumented runs are slower, so read the shares). Top 10 by self time, from `gprof -b -p`, the span types shortened. Client-side functions (`ByteReader`, `Decode`, `SimulatedPilot::Next`) are not server cost.

Clustered, 200 sessions:

```
  %   cumulative   self              self     total
 time   seconds   seconds    calls  ms/call  ms/call  name
 11.70      0.11     0.11 51219200     0.00     0.00  Neuron::ByteReader::ReadFloat(float&)               (client)
 10.64      0.21     0.10 25196324     0.00     0.00  Neuron::ByteWriter::WriteUint32(unsigned int)
 10.64      0.31     0.10   211231     0.00     0.00  Game::LaserShots::Travel(...)
  7.45      0.38     0.07 55583000     0.00     0.00  Neuron::ByteReader::ReadUint8(unsigned char&)       (client)
  7.45      0.45     0.07    80000     0.00     0.00  Game::Encode(Game::SectorSnapshot const&, std::span<...>)
  7.45      0.52     0.07     1200     0.06     0.06  Game::FlightServer::PassOn()
  6.38      0.58     0.06 34003000     0.00     0.00  Neuron::ByteReader::ReadUint32(unsigned int&)       (client)
  5.32      0.63     0.05   239400     0.00     0.00  Game::SimulatedPilot::Next(Game::SectorSnapshot const&)  (client)
  5.32      0.68     0.05    79800     0.00     0.00  Game::Decode(std::span<std::byte const>, Game::SectorSnapshot&)  (client)
  3.19      0.71     0.03     1200     0.03     0.03  Game::FlightServer::ResolveRams()
```

Spread, 200 sessions:

```
  %   cumulative   self              self     total
 time   seconds   seconds    calls  ms/call  ms/call  name
 13.89      0.10     0.10 42388136     0.00     0.00  Neuron::ByteReader::ReadFloat(float&)               (client)
 11.11      0.18     0.08   735389     0.00     0.00  Game::FirstEntry(...)
 11.11      0.26     0.08    80000     0.00     0.00  Game::UpdateSensed(...)
  9.72      0.33     0.07    84915     0.00     0.00  Game::LaserShots::Travel(...)
  6.94      0.38     0.05 52298675     0.00     0.00  Neuron::ByteReader::ReadUint8(unsigned char&)       (client)
  6.94      0.43     0.05 13755507     0.00     0.00  Neuron::ByteReader::ReadUint32(unsigned int&)       (client)
  6.94      0.48     0.05      400     0.12     0.62  Game::FlightServer::SendSnapshots()
  5.56      0.52     0.04   239400     0.00     0.00  Game::SimulatedPilot::Next(Game::SectorSnapshot const&)  (client)
  5.56      0.56     0.04     1200     0.03     0.03  Game::FlightServer::ResolveRams()
  2.78      0.62     0.02     1200     0.02     0.03  Game::SensorCoverage::InRange(...)
```

(A sample is 10 ms and these totals are under 1 s, so single rows are a few samples: 5 % is 5 to 7 samples. The shapes are what to read.) What it says: the quadratic and cubic terms are out of the top. `FirstEntry` fell from 24.7 and 17.2 million calls to 0.7 million in Spread, and `Travel` itself, now scanning every ship's box for each shot, is the shot cost that remains (10.6 % and 9.7 %); a grid for the ships would remove the scan, and is not worth its code until a measurement past 400 sessions asks. What is left on the server is the encoding of what each pilot senses, the shots' scan, and `UpdateSensed` and `SendSnapshots`' own loops, which are linear in ships per pilot, as the snapshot's size is.

## What this forecloses

- **The wire is untouched, so bandwidth is what ADR-016 measured** (95,620 bytes per session per second at 200 clustered, 201,682 at 400 spread). It is set by what each snapshot lists, which is the owner's decision (§0) and, for who senses what, the allies question below. Quantized positions or velocities sent only on change would be a new message kind and have not been started.
- **The ram loop's cost is not independent of how often ships are pushed.** A ship that is pushed is tried against every later ship that tick, so a pile of ships all overlapping one another is back to the old quadratic cost; it is bounded by the ships involved, not all of them.
- **`SpatialGrid` is rebuilt every tick it is used and nothing is kept between ticks.** It sorts, so a build is n log n; at 400 ships that is small beside the rest of the tick, and no figure here says otherwise.
- **`SensorCoverage::ReachOf` visits every observer in the cells near a point.** In a very dense cluster of one faction that can be many, though it stops at the first within the inner range. A pile of hundreds of one faction in a few cells all beyond range of a point is the unmeasured worst case.
- **`MayReach` is a pre-test with a margin, not a grid.** Shots still scan every ship.
- **Windows is unverified.** All of this was built and tested with g++ and clang++ and sanitizers on Linux; nothing here is Windows-only code, but MSVC has not compiled it.

## Left open

- **Who counts as an ally for sensors.** Still the whole faction. Computing a faction's coverage once is the same whatever the answer, but a smaller group (a fleet) would make more, smaller coverages, and would cut each snapshot, which is where the remaining server cost and all the bandwidth are. The owner's question, `MVP-Network.md` §6.
  *2026-12-13: answered: allies who share sensors are a smaller group the player is in (a fleet or a squad), not the whole faction. The server here still shares by faction and is unchanged; coverage per group is a later slice, and how a group forms and its size are open (`Design.md` §2).*
- **The load target and the bandwidth ceiling** (§0), which the owner sets from the Release figures on their machine (confirmed 2026-12-13: the bytes-per-player target comes after that Release measurement). The figures above are a Linux container's, over loopback, under load.
- **Over QUIC** (step 2): this is the loopback only; the stack's own cost is added to the table in §7 when step 2 is merged.
  *2026-12-13: step 2 merged on top of this; [ADR-019](ADR-019-quic-on-localhost.md) has the QUIC figures for this server, with the server's CPU.*
