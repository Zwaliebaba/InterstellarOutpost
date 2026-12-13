# ADR-031 — A docked Miner is sent to its owner alone, Miners do not ram each other, and a refused order is logged in Debug

**Status:** accepted, 2026-12-13. The owner's answers after MVP 4's steps 4 and 5 ([`MVP-Mining.md`](../MVP-Mining.md) §0, 16 to 19). Changes what ADR-024 left open (the docked Miners every player sensed, and the Miners that rammed each other) and adds one Debug log line to ADR-029's dropped orders.

## Context

ADR-024's measurement found that every player's two Miners dock at the same two berths, and that every player whose side has a ship near the dock sensed every Miner there. At 400 sessions that was about 800 more ships in every snapshot: the snapshot bytes went from 185 to 682 KB a second a session and the tick p50 from 1.1 to 3.8 ms. It also found that Miners of different players, sent to one rock, ram each other and destroy each other (ADR-012's PvP rule). ADR-029 drops an order the player may not give and counts it, silently. The owner decided four things:

1. A docked Miner is sensed only by its owner. It appears to others when it undocks, as any ship entering sensor range does, and leaves their view when it docks.
2. Miners of different players pass through each other and take no ramming damage from each other. Drones and combat ships still ram and damage Miners.
3. The minimap shows the whole belt (no code; recorded in `MVP-Mining.md` §0, 18). That settles the open item in ADR-030, which draws every rock the frame holds.
4. A refused order stays silent for the player, and its marker still shows. A Debug build logs the `DroppedOrders` count.

## Decision

**1. The filter is in `FlightServer::SendSnapshots`**, after `UpdateSensed` and in the pass that builds a player's ship list. A ship is dropped from a player's list when it is a Miner whose `MinerWork::Phase()` is `MinerPhase::Docked` and the player is not its owner (`Combatant::playerId`). It is also dropped from `Pilot::sensed`, the list the sensors' hysteresis reads, so a Miner that undocks is "sensed before" for nobody else: it appears once it is within `SENSOR_RANGE_TILES`, as a ship coming into range does, and not earlier because it sat in the hysteresis band while docked. The wire format is unchanged (`FLIGHT_PROTOCOL_VERSION` stays 1): a client already treats a ship missing from a snapshot as out of sensing. The test is on the phase, not the position, so a Miner that is `Docked` but nudged off its berth is still hidden, and one `Hauling` that has reached the berth is shown until its next tick.

The filter is not in `SensorRange`, which knows contacts and observers and nothing of owners, and not in the shared per-tick records (`records`, `ownerRecords`), which are encoded once for everyone. It costs one `vector<bool>` of the ship count a tick and one test per sensed ship per player.

**Docked Miners stay observers for their side.** `RefreshCoverage` still counts every ship of a faction. A docked Miner at the berth adds to its side's coverage only what the Starbase area already gives its owner's other ships, but a player whose Frigate is far away, or destroyed, still senses the dock through their own Miners, which is what `TheMinersAreSensorsForTheirSide` tests and what the player would expect of ships at their own base. Removing them as observers would also change which events a side is told of at the dock, a second behavior change nobody asked for. What it costs: a docked Miner makes other players' ships near the dock sensed by its side; that is information about ships, not about the Miner, and the Starbase's safe zone covers the berths. The coverage grid's cost is one entry a ship either way.

**Events about a hidden docked Miner.** The berths are inside the Starbase's safe zone (`MvpSafeZones`), where nobody damages or is damaged: no ram, no shot and no destruction can happen to a Miner at a berth, and a ram between two ships there is not resolved at all (`CanDamage`). So in the shipped sector there is no event to hide. In a sector with no safe zone (the tests'), a collision or shot event at the berths names a ship the receiving player does not have; events are sent by where they happen, not by ship, so the client would be told of a collision with an id it has no ship for (what `FlightScene` does then was not checked). This was not filtered, because nothing can happen there in the game that ships.

**2. The ram rule is in `FlightServer::ResolveRams`**: a pair in which both ships are `ShipClass::Miner` is skipped with the pairs that cannot damage each other, so neither is pushed apart, stopped or damaged and no `ShipsCollided` is made. Every Miner belongs to a player, so "two Miners" is "two players' Miners", and two Miners of one player already passed through each other (`CanDamage` is false between ships of one player in PvP and of one side in PvE); `APlayersOwnMinersPassThroughEachOther` pins that. Shots are untouched (a Miner has no gun), and a Frigate or a drone ramming a Miner is judged by `CanDamage` as before (`AFrigateStillRamsAndDamagesAnotherPlayersMiner`; a drone's shots at a Miner are `OutsideTheSafeZoneADroneAttacksAMiner`). The rule lives in `ResolveRams` and not in `CanDamage` because `CanDamage` also decides who a shot may hit and who a drone targets; the owner's answer was about rams.

**3.** Recorded in `MVP-Mining.md`; no code.

**4. The log is in `InterstellarOutpost/Main.cpp`**, in the frame loop after `server.Tick()`, under `#if defined(_DEBUG)`: when `server.CurrentTick()` is a multiple of 3600 (one minute of ticks) and `DroppedOrders()` differs from the count last logged, it calls `OutputDebugStringA("Server: N orders dropped so far.")`. That is how this executable already tells the debugger something (`OutputDebugStringW` in `FlightScene.cpp`); no logging framework. A Release build compiles none of it. The player is told nothing and `FlightScene` still shows the marker.

## Measurement

**Method.** The same as ADR-024's: Linux container, g++ 13.3 `-O2 -DNDEBUG`, `MeasureRun.cpp` and the portable sources against a throwaway `main` kept outside the repository and QUIC stubbed out, `--measure 400 <layout> loopback 10 [mining]` (600 ticks of warm-up, 600 measured), unpaced. *Before* is the tree at the head of the integration branch (`f595428`), *after* is this change; each cell is the median of three runs, taken in three batches, each batch running before then after for every cell. **The machine was shared with other jobs**: `uptime` before the batches gave load averages of 7.72, 6.33, 2.99; 3.39, 5.24, 3.11; and 6.72, 5.64, 3.58 (1, 5 and 15 minutes), so the tick times carry noise (the three runs of one cell differ by up to 15 %); the byte and ship counts did not vary.

| Layout | Miners | Before: tick p50 / p99 µs | After: tick p50 / p99 µs | Snapshot bytes a session a second: before / after | Ships sensed a snapshot: before / after |
|---|---|---:|---:|---:|---:|
| clustered | docked | 5,748 / 20,106 | 4,783 / 15,693 | 682,314 / 203,514 | 996.5 / 198.5 |
| spread | docked | 6,440 / 22,791 | 6,706 / 18,021 | 710,503 / 231,703 | 1,140.2 / 342.2 |
| clustered | mining | 3,000 / 21,488 | 4,449 / 20,572 | 457,430 / 681,212 | 409.3 / 994.6 |
| spread | mining | 3,435 / 21,374 | 4,932 / 20,646 | 485,616 / 709,401 | 553.1 / 1,138.3 |

What the figures say:

- **Docked, the bytes and the ships sensed fall to near the figures before Miners existed** (ADR-024: 185,234 and 194.5 clustered, 201,924 and 338.2 spread; here 203,514 and 198.5, 231,703 and 342.2). The remaining difference is each player's own two Miners, in their snapshot at about 2 ships of 200. That is the filter doing what it was written for.
- **The tick did not fall with them.** Clustered it fell from 5.7 to 4.8 ms, spread it did not move, inside the noise. These tick times are higher than ADR-024's (3.8 and 4.6 ms for the same cell) because of the load, so the comparison is only between the two columns here. ADR-024's 1.1 ms before Miners is not reached. The tick's cost was not profiled; the likely remainder is `ResolveRams`, whose grid still holds all 800 Miners in the berths' cells and visits each pair before the rule skips it. That is a candidate for a later change (take docked Miners out of the ram grid when no other ship is in their cell) and was not tried, because the owner's answers did not ask for it.
- **With the Miners mining, the load went up, not down.** Before, Miners sent to one rock rammed each other until 437 of 800 were destroyed and waiting (ADR-024's diagnostic), so fewer ships were in flight to sense. Now none are destroyed by each other, 800 Miners work one rock, every player senses every working Miner, and the bytes rise by about half (457,430 to 681,212 clustered) with the tick. This is the measurement's own worst case, every session sending both Miners at the one rock nearest the dock, and the filter does nothing for it by design: a Miner in the belt is a ship in range like any other. It is the figure the owner's load target (§0, 15; ADR-020) should be read against, not the docked row.

## What this forecloses

- **A player cannot see a rival's docked Miners**, so they cannot know whether a rival has Miners at home, or cut them off at the berth (which the safe zone forbids anyway).
- **Miners are not an obstacle to each other anywhere**, in the belt too: two players' Miners can share a point at a rock, which is drawn as overlapping sprites.
- **Hiding is by phase.** A second kind of ship that docks (a hauler) is not hidden until the filter learns it; the test names `ShipClass::Miner`.
- **A refused order has no feedback to the player at all**, in Release; a Debug build's count says how many, not which or why.

## Left open

- **The tick at 400 sessions**, as above: `ResolveRams` over docked Miners is the candidate and is unmeasured.
  *2026-12-13: profiled and fixed in [ADR-032](ADR-032-server-tick-with-miners.md), with no change of behavior. `ResolveRams` was a third of the tick, trying some 350,000 pairs of docked Miners a tick only to skip them, and the sensors went through every docked Miner before this filter dropped them; the tick p50 at 400 sessions halved, to 2.1 to 2.6 ms. ADR-032 also replaced the `mining` load above (every Miner to one rock) with Miners spread over the belt, so the `mining` rows here are not comparable with its.*
- **A rival's Miner in the hysteresis band** when it undocks is not shown until it is within `SENSOR_RANGE_TILES`; whether it should be is a visual question for the owner.
- **ADR-030 line "Whether the map should only show the sensed ones"** is now settled as the whole belt; ADR-030 itself was not edited.

## Verification

All on Linux: the repository's portable code and every test suite built with g++ and clang++, and with g++ under AddressSanitizer and UndefinedBehaviorSanitizer; clang-tidy over the changed `.cpp` that builds on Linux; `Build/CheckFormat.py` and `Build/CheckProjectFiles.py`; `InterstellarOutpost/Main.cpp` compiled syntax-only with MinGW with and without `_DEBUG`. **Not built with MSVC and not run**: the Debug log line is for the owner to see in the debugger's output window on Windows. With the change to `FlightServer.cpp` taken out and the tests kept, four tests fail (`EachShipIsAnEntityWithItsOwnId`, which now expects each player to be sent their own Miners and the other's Frigate, and three of the new Miner tests; a fifth failure, `HudTests::TheMinimapShowsTheRocksAndTheOwnMinersInTheirRamp`, is there before this change too, from the palette work in parallel). The remaining new tests pin behavior that did not change (a Frigate still rams a Miner, a player's own Miners still pass through each other).
