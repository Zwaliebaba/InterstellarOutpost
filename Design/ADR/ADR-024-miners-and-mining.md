# ADR-024 — Miners and mining: owned ships, a work loop beside the order pilot, berths at the dock, and the stockpile

**Status:** accepted, 2026-12-13. Step 3 of MVP 4 ([`MVP-Mining.md`](../MVP-Mining.md) §4, §7, §9). Built on ADR-010's snapshot and events, ADR-011's orders and drones, ADR-012's damage and rams, ADR-015's ship sizes, ADR-017's safe zone, ADR-018's faction colours, ADR-020's sensor grid, ADR-022's universe store and ADR-023's belt. Orders are given in code and, in Debug builds, by a test key; the mouse and `OrderRequest` are step 4's.

## Context

`MVP-Mining.md` §4 settles what a Miner is and what its two orders do: a ship of the player's with the Frigate's flight model, 60 hull and 20 shield, no gun; `MineOrder{rock}` cuts 10 ore a second within 1.5 tiles of the rock until the hold's 100 is full or the rock is gone, hauls it to the dock, unloads it into the stockpile at once and goes back; `DockOrder` goes home, unloads and waits; a stall rule instead of path-finding; destruction loses the cargo and keeps the order. §7 adds `ownedByYou`, `mining` and the own Miners' cargo to `SensedShip`, and a `Stockpile` message. It leaves these to the step:

- where the work loop lives, given that `OrderPilot` only steers;
- whether two Miners at the dock point jam, and what to do if they would;
- what exactly goes on the wire, and when the stockpile is sent;
- what the universe store keeps of a Miner;
- a Debug test key that step 4 can delete;
- what the Miners cost `--measure`.

## Decision

### The ship

**`ShipClass::Miner` (value 2).** `ShipHalfExtentTiles` gives it the Frigate's `SHIP_HALF_EXTENT_TILES`, `FullDurability` gives it `MINER_HULL` and `MINER_SHIELD`, and it flies the Frigate's `ShipFlight`. It never fires: no command a Miner is given asks to. The client draws it with `Spaceship-Miner`, its engine animation and its `Pivot`/`Gun` slices at the 16 facings, which `FlightScene::Load` checks as it does the Frigate's and the Destroyer's, in its faction's ramp. Its shield flash, explosion and arrival are the `Small` ones (`EffectSizeName`), and its debris is drawn in its faction's colours by the destruction path the other ships use.

**`MINERS_PER_PLAYER` (2) is in `MiningTuning.h`.** A player's Miners are made when the server first admits their id, docked, with no order; they wait at their berths until given one.

### Ownership is the controlling player id, which a ship already has

Step 1 gave every ship a `Combatant{faction, playerId}`: the controlling player, nil for a drone. **A Miner carries its owner's id there**, and nothing else marks ownership. It already does what §4 asks:

- **ADR-012's rule that ships of one player never damage or ram each other** covers a player's Frigate and Miners, so the three pass through one another.
- **Sensors are per faction over every ship of it** (ADR-020), so a player's Miners are their side's observers with no change.
- **Orders**: `FlightServer::OrderMiner(playerId, shipId, order)` accepts an order only for a connected player's own Miner, and a `MineOrder` only for a rock in the belt (`AMinerTakesOnlyItsOwnersOrdersAndOnlyAMinersOrders`). Step 4's `OrderRequest` will call it.

### The work loop: `MinerWork`, beside `OrderPilot`

`MineOrder{rockId}` and `DockOrder{}` join ADR-011's `Order` variant, but **`OrderPilot` does not fly them**: an `OrderPilot` given one holds still. Its `NextCommand` is pure steering over a ship lookup, and mining has to read and cut the belt and deliver into a stockpile, which `OrderPilot` has no business holding. So **`MinerWork` (`GameLogic/Mining.h`)** holds a Miner's order, its **phase** (`MinerPhase`: `Docked`, `ToRock`, `Mining`, `Hauling`, an explicit state), its hold, its cut timer and its stall clock. Each tick `MinerWork::Step(ship, berth, belt, tick)` returns the command and the ore delivered. **The steering is `OrderPilot`'s**: `SteerTo`, which `MoveTo`, `Patrol` and `Attack` already used, is now public and `MinerWork` calls it.

| Phase | What it does | Leaves for |
|---|---|---|
| `Docked` | Holds at its berth (closes in again if pushed off). | `ToRock` when it has a `MineOrder` and the rock, or another, is in the belt; `Hauling` if it holds ore. |
| `ToRock` | Steers to stop `MINING_STANDOFF_TILES` (0.75) from the rock's edge. | `Mining` once the edge is within `MINING_RANGE_TILES` and it faces the rock. |
| `Mining` | Holds still, turned to the rock; one ore every `MINING_CUT_TICKS` (6) through `BeltSimulation::Mine(rock, 1)`. | `Hauling` when full, or when the rock goes with ore aboard; `ToRock` when the rock drifts out of range. |
| `Hauling` | Steers to its berth. | `Docked` within `ARRIVE_TILES` (0.5) of it, unloading the whole hold into the stockpile that tick. |

- **Range is measured from the rock's edge**, not its center: `|rock − ship| − radius ≤ 1.5`. A Large rock's radius (1.26) and the Miner's half square (0.4) add to more than 1.5, so a center measure would put a Large rock out of reach for good.
- **After unloading** it goes back to its rock, or, if that is gone, to the rock nearest the dock. With none in the belt it waits docked, and sets out when one enters (`WithTheBeltEmptyAMinerWaitsDockedUntilARockEnters`).
- **The rock goes mid-cut** (cut out, or drifted out of the belt): with ore aboard it hauls home (§4's "until full or the rock is gone"), and then goes to the rock nearest the dock (`ARockGoneMidCutSendsTheMinerHomeWithWhatItCutAndThenToTheNextRock`). **The rock goes before it gets there**: it turns to the rock nearest itself (`ARockGoneBeforeTheMinerReachesItTurnsItToTheNearest`).
- **A cutting Miner holds still.** The rock drifts 0.1 tile a second, so after about 7 s its edge leaves the 1.5 and the Miner closes in again: the sparks stop for the second or so it takes.
- **The stall rule** applies on the way to the rock: a Miner out of range that has not moved `STALL_TILES` (0.5) from where it last anchored in `STALL_TICKS` (180) takes the rock nearest it other than the one it was flying to (`AMinerHeldUpOnItsWayTurnsToTheNextNearestRock`: a rock across the line from the berth). The haul home is along a line the placement tests keep clear, so it has no stall rule.
- **`DockOrder`** sends a Miner home from any phase with what it holds, unloads it and waits (`ADockOrderBringsAMinerHomeToUnloadAndWait`). **A repeat of the same `MineOrder` changes nothing**, so step 4's clicks don't restart a cycle; a new one sends a Miner on its way out to the new rock at once, and a full one home first.
- **In the tick** the players' Frigates fly first, as before; then the drones' commands and the Miners' are worked out from the sector as it stands, and the drones fly, then the Miners. What one Miner cuts is gone from the belt for the next.

### The dock: a berth for each Miner

§4 puts the dock point at `SHIP_START_WORLD` and asks whether two Miners there jam. **They cannot**: the dock is inside the safe zone, where ADR-017 lets every ship pass through every other, and a player's own ships pass through each other anywhere. But three ships of one player on one point would be drawn on top of each other, the Frigate arriving at `SHIP_START_WORLD` over both Miners.

**So each Miner has a berth: `MinerDockWorld(i)` is `SHIP_START_WORLD + (2.5 · (i + 1), 0)`, (49.5, 25) and (52, 25)**, a row east of the start along +x (down-right on screen), 6.5 and 9 tiles off the Starbase's east face. Every player's Miners use the same two berths, as every player's Frigate uses the same start. Both berths are in the safe zone, and **the straight haul from every half tile of the belt to each berth passes no station within a tile of the Miner's square** (`TheBerthsAreInTheSafeZoneApartAndHaveAClearHaulLineFromTheWholeBelt`, the test ADR-023 runs for the start). A first layout put the berths 1.25 tiles either side of the start; the berth on the west failed that test, its line from the belt's upstream end passing within a tile of the Starbase's corner, which is why both are east.

Nothing jams there: both Miners of a player cut one rock and unload at their own berths (`BothMinersWorkOneRockAndBothUnloadAtTheirOwnBerths`), and two players' Miners share the berths with no collision (`TheMinersOfTwoPlayersShareTheBerthsWithoutJamming`).

### The stockpile

**A `std::uint32_t` of ore per player**, raised only when a Miner unloads (adding saturates rather than wraps), kept with the player while they are away and in the universe store. `FlightServer::StockpileOre(playerId)` reads it for a connected or an absent player.

### Destruction and return

A Miner at zero hull is removed as any ship is, with ADR-012's `ShipDestroyed`. Its `MinerWork` loses its hold and goes back to `Docked`; **its order stays**. Exactly `MINER_RESPAWN_TICKS` (900) later it arrives at its berth by FTL jump, a new entity with full hull and shield, and on its next tick sets out on its order again (`ADestroyedMinerLosesItsCargoAndComesBackDockedWithItsOrder`, with a drone attacking a Miner cutting a rock). Drones need no change (`OutsideTheSafeZoneADroneAttacksAMiner`); inside the safe zone a Miner takes no damage (`InTheSafeZoneAMinerTakesNoDamage`).

### Leaving and coming back

**A player's Miners leave the sector with them and come back with them**: the server removes all three of their ships when the connection closes, keeps each Miner's ship, phase, order and hold in the player's record, and a later `Hello` brings each back where it was, by FTL jump, or its countdown if it was destroyed (`APlayerWhoLeavesTakesTheirMinersAndFindsThemAsTheyWere`). An absent player's Miners do nothing.

### The protocol

**`FLIGHT_PROTOCOL_VERSION` stays 1.** This MVP is unreleased, as it was for steps 1 and 2 (ADR-023's merge section), so no build speaking version 1 without these records was ever out.

- **`SensedShip` gains four bytes, 26 → 30** (`SENSED_SHIP_BYTES`): `ownedByYou` (bool), `mining` (bool), `cargoOre` (uint8, at most `MINER_CAPACITY`; a static assert holds that to a byte) and `minerPhase` (uint8, `MinerPhase`). `ShipClass` accepts 2. `Decode` refuses a bool that is not 0 or 1, cargo over capacity and a phase out of range.
- **What each player is told.** `ownedByYou` is set on every ship the receiving player owns, their Frigate included; the owner's id is never sent. `mining` goes to everyone who senses the Miner: the sparks are visible. Cargo and phase go only to the owner; everyone else reads 0 and `Docked` (`OwnersSeeTheirMinersHoldAndPhaseAndOthersOnlyThatTheyMine`). The snapshot keeps ADR-010's encode-once shape: each ship is encoded once for everyone and, if a player owns it, once more for its owner, and each player's snapshot picks the owner's copy for their own ships. That is one extra encode per player-owned ship per snapshot tick, not one per recipient.
- **`Stockpile{ore}` is `MessageKind::Stockpile` (4), five bytes**: the kind and a uint32. It goes to its player only, after the snapshot of the tick it rose in, and once after their `Hello`, after their first snapshot, so a connection's first message after its `Hello` is still a snapshot. `Decode` is strict, as every message's is.
- **`FlightClient`** reads a `Stockpile` inside `Receive` and keeps it (`StockpileOre()`, nothing before the first), and keeps the own Miners of the last snapshot (`OwnMiners()`). Anything else a server would not send still closes the connection.
- **`OrderRequest` is not in this step**; step 4 adds it.

### What the universe store keeps

**`PLYR` grows from 63 to 161 bytes a player**: after the Frigate, the stockpile (uint32), then for each Miner its ship as the Frigate's (38 bytes, where a destroyed one's position is where it was lost and its countdown is kept), its hold (uint32), its phase (uint8) and the rock its `MineOrder` names (uint32, 0 for a `DockOrder`): 47 bytes a Miner. `DecodeUniverse` refuses a hold over capacity, a phase out of range, and a Miner on its way to a rock or cutting one with no rock named. A restored server's Miner carries on with its cycle (`ARestoredServerCarriesOnWithAMinersCycle`), and `UniverseRecordTests` round-trips every new field.

**Not kept**: how far a Miner was through cutting its next ore (at most 5 ticks of work) and its stall clock (restarted from where it is), like the drones' orders in ADR-022.

**`UNIVERSE_FORMAT_VERSION` stays 1**, for the same reason as the protocol's: no `Universe.dat` has left this unreleased MVP. A `Universe.dat` written by the build before this step has a `PLYR` section of 63-byte records, which this build refuses as unreadable with the message that names the file; it is deleted to start again (§0, 14).

### The Debug test key

Until step 4's mouse, **in Debug builds, holding M sends both of the player's Miners a `MineOrder` on the rock nearest the dock**, each tick it is held (a repeat of the same order changes nothing). It is one `#if defined(_DEBUG)` block in `Main.cpp`'s frame loop, after the F8 delay key, calling only `NearestRock`, `FlightServer::MinerShips` and `FlightServer::OrderMiner`, which step 4 keeps. **Step 4 deletes that block and nothing else.** M is not used by `FlightInput` or anything else.

### `--measure`

**Every session now has its two Miners**, docked at the berths, because every session is a player. **`--measure <sessions> <layout> <transport> <seconds> mining`** gives each session's Miners a `MineOrder` on the rock nearest the dock as soon as they are in the sector (on the first tick), so they work the belt from the start of the warm-up. The output line and the CSV gain a last column, `miners`, `docked` or `mining`. An older `measure.csv` keeps its old header; delete it before comparing.

### Other changes

- **`FlightServer::ShipWithId` and `FindShip` halve the ship list** (`std::ranges::lower_bound`) instead of searching it. Ships are added with ever larger ids and erased without reordering, so the list is sorted by id. Every Miner looks its ship up every tick, so with three ships a player a straight search would grow with the square of the players. This was not measured on its own.
- **Tests that counted ships or shots changed**, because a player is now three ships: `FlightServerTests` counts `1 + MINERS_PER_PLAYER` ships a player and finds each arrival by id; `OnlyShipsOfOneFactionShareTheirSensors` checks the Frigates, since rivals' docked Miners sense each other at the shared berths. In `ADroneBreaksOffWhenItsTargetEntersASafeZone` and `ADroneGivesUpOnAPlayerPastItsLeash`, with no safe zone round the dock, the drone turns on the player's docked Miners once the Frigate is out of its reach: both now count only its shots at the Frigate, and the leash test checks the drone is back by its patrol rather than on it. `FlightProtocolTests` and `UniverseRecordTests` follow the new sizes.

## Measurements

**Same machine and procedure as ADR-020's and ADR-022's tables: Linux container, g++ 13.3 `-O2 -DNDEBUG`, 4-core Intel Xeon at 2.10 GHz, loopback, 10 simulated seconds (600 ticks of warm-up, then 600 measured ticks) a run, unpaced, with `MeasureRun.cpp` and the portable sources built against a throwaway `main` kept outside the repository and QUIC stubbed out. Each cell is the median of three runs, taken in three batches; each batch ran, for every cell, the build before this step (the tree at the merge of steps 1 and 2), then this step's build with the Miners docked, then with `mining`.** `uptime` before the batches gave load averages of 2.83, 1.86, 2.18; 1.27, 1.58, 2.04; and 1.18, 1.42, 1.92 (1, 5 and 15 minutes). The snapshot bytes were identical in all three runs of every cell. Not the owner's machine; the owner's Release figures replace these.

| Sessions | Layout | Before: tick p50 / p99 µs | Docked: tick p50 / p99 µs | Mining: tick p50 / p99 µs | Snapshot bytes a session a second: before / docked / mining | Ships sensed a snapshot: before / docked / mining |
|---:|---|---:|---:|---:|---:|---:|
| 25 | clustered | 31.2 / 94.7 | 68.8 / 170.4 | 43.5 / 126.0 | 15,375 / 48,111 / 28,124 | 19.2 / 71.2 / 31.5 |
| 25 | spread | 20.4 / 64.5 | 53.5 / 155.9 | 38.2 / 124.2 | 4,415 / 36,055 / 14,427 | 5.5 / 57.5 / 16.0 |
| 50 | clustered | 68.0 / 213.0 | 176.6 / 541.5 | 82.6 / 265.9 | 27,952 / 91,760 / 39,433 | 32.6 / 134.6 / 43.8 |
| 50 | spread | 61.0 / 186.5 | 135.8 / 367.7 | 62.1 / 235.0 | 10,028 / 72,498 / 18,154 | 15.9 / 117.9 / 24.5 |
| 100 | clustered | 158.7 / 610.1 | 432.5 / 1,505.6 | 219.8 / 1,004.0 | 51,603 / 177,508 / 90,417 | 58.8 / 260.8 / 91.7 |
| 100 | spread | 126.8 / 408.3 | 426.9 / 1,449.9 | 196.3 / 958.2 | 29,801 / 155,107 / 68,015 | 51.3 / 253.3 / 84.2 |
| 200 | clustered | 406.3 / 2,024.6 | 1,177.1 / 4,530.5 | 734.4 / 4,135.6 | 95,862 / 345,562 / 229,563 | 106.3 / 508.3 / 217.7 |
| 200 | spread | 369.5 / 1,563.9 | 1,165.2 / 3,939.7 | 750.8 / 4,003.1 | 76,398 / 328,307 / 212,305 | 133.8 / 535.8 / 245.2 |
| 400 | clustered | 1,110.9 / 6,848.5 | 3,770.3 / 15,219.3 | 2,385.0 / 17,114.0 | 185,234 / 681,994 / 457,110 | 194.5 / 996.5 / 409.3 |
| 400 | spread | 1,202.0 / 5,848.7 | 4,645.2 / 18,969.5 | 2,785.1 / 17,370.8 | 201,924 / 710,183 / 485,296 | 338.2 / 1,140.2 / 553.1 |

The checkpoints, from the same runs (two a run, so a "p99" is the larger of two):

| Sessions | Layout | On the tick thread p50 µs: before / docked / mining | Encode p50 ms: before / docked / mining | Write + flush + rename p50 ms: before / docked / mining | Bytes a checkpoint: before / docked / mining | Skipped |
|---:|---|---:|---:|---:|---:|---:|
| 25 | clustered | 4.9 / 8.9 / 7.5 | 0.060 / 0.087 / 0.075 | 1.29 / 1.55 / 1.49 | 2,122 / 4,572 / 4,551 | 0 |
| 100 | clustered | 13.3 / 25.5 / 21.0 | 0.101 / 0.170 / 0.163 | 1.54 / 1.61 / 1.69 | 6,847 / 16,647 / 16,584 | 0 |
| 400 | clustered | 53.1 / 111.3 / 90.6 | 0.224 / 0.553 / 0.534 | 1.61 / 2.26 / 2.19 | 25,747 / 64,947 / 64,905 | 0 |
| 400 | spread | 58.1 / 126.3 / 98.1 | 0.215 / 0.517 / 0.523 | 1.87 / 1.99 / 2.24 | 25,747 / 64,947 / 64,905 | 0 |

What the figures say:

- **The docked Miners are the cost.** Every player's Miners sit at the same two berths and are observers, so every player whose side has a ship at the dock senses every Miner there: 400 sessions are sent about 800 more ships each, in both layouts (spread's eight factions all have Miners at the dock). That multiplies the snapshot bytes by 3.1 to 8.2 and the ships sensed by 3.4 to 10.5, and the tick p50 by 2.2 to 3.9. Where the tick's time goes inside was not profiled; the sensing and encoding grow with the ships sensed, and the ram grid holds 800 ships in the two berths' cells.
- **With `mining` the figures fall back part of the way, for a reason that is not cheaper mining.** Every session's Miners are ordered to one rock at once. In PvP the Miners of different players ram each other once outside the safe zone, and the drones of route B attack them on the way. Measured with a diagnostic copy of the run (outside the repository) that counts the Miners' phases at the end: at 25 sessions 32 of 50 Miners were destroyed and waiting to come back after the 20 s, and at 400, 437 of 800. With the drones taken out of that copy the counts were 32 and 390, so the rams between players' Miners are most of it. Fewer Miners in the sector is fewer ships to sense and send.
- **The checkpoint grows with the record**: 98 bytes a player, 39,200 at 400 (25,747 → 64,947, which `PLYR`'s 161 bytes a player gives exactly), about 0.1 ms on the tick thread once every 300 ticks, and 0.5 ms to encode on the worker. Nothing was skipped.

## What this forecloses

- **Ownership is the controlling player.** A ship given to another player, or a ship with an owner who doesn't control it, would need a field of its own.
- **Mining is a property of the ship's work, not of `OrderPilot`.** A second kind of worker (a hauler, a builder) gets its own work loop beside `MinerWork` rather than more orders in `OrderPilot`.
- **The berths are fixed points shared by every player.** A dock per player, or a queue, is a later decision.
- **The stockpile is a single number.** A second resource is a second field in the record and the message.

## Left open

- **Every Miner at the dock is sensed by everyone near it.** The berths are shared, every player's Miners are observers, and in the measurement above that is what costs the most: about 800 more ships in every snapshot at 400 players, three to four times the tick and the bytes. A per-player dock, or not sending docked Miners to other players, is for the owner to decide with the load target (`MVP-Mining.md` §0, 15; ADR-020).
- **A destroyed Miner's countdown is not on the wire.** `OwnMiners()` holds only Miners in the sector, so step 5's `Destroyed 12 s` needs either the countdown in a record or the client counting from the `ShipDestroyed` it saw.
- **`Hud.cpp` does not know a Miner**: `ShipClassName`, `FullHullPoints` and `FullShieldPoints` read a Miner as a Frigate. They are only asked about the own ship, which is never a Miner; step 5 changes them if its panel uses them.
- **A drone can hold at a bearing it cannot fire on.** ADR-011's attack steering closes to `ATTACK_RANGE_TILES` and fires within half a facing step; a target a few degrees past that, as a docked Miner was in one test, is held at range and never shot. It was so before this step and is not changed here.
- **Different players' Miners ram each other** outside the safe zone, as any two players' ships do in PvP (ADR-012). Miners sent to one rock converge on it and destroy each other, which the `mining` measurement shows at every size. Whether Miners should ram, or stand off a rock at separate points, is for the owner.
- **Absent players' Miners stand still.** Whether a player's Miners should work while they are away is a design question.
- **Path-finding**: still none (§4).

## Verification

All on Linux:

- The repository's portable code and every test suite, built with g++ and with clang++: `430 tests, 0 failed` each. The same with g++ under AddressSanitizer and UndefinedBehaviorSanitizer: `430 tests, 0 failed`, with no sanitizer report.
- clang-tidy over every added or changed `.cpp` that builds on Linux; `Build/CheckFormat.py` and `Build/CheckProjectFiles.py` clean.
- `FlightScene.cpp`, `Main.cpp` and `MeasureRun.cpp`, which are Windows-only, compiled syntax-only with MinGW, with and without `_DEBUG` (the test key's block).
- `--measure`, as above.

**Not built with MSVC, not run, and not looked at.** The Miners' sprites, their engine animation, the sparks at the cutter head, the test key and the destruction effects on screen are for the owner to check on Windows (`MVP-Mining.md` §8).
