# ADR-032 — The server's tick with 800 Miners: the rams and the sensors skip what cannot matter, and `--measure mining` spreads the Miners over the belt

**Status:** accepted, 2026-12-13. Follows [ADR-031](ADR-031-miner-visibility-and-ramming.md)'s open item on the tick at 400 sessions, and [ADR-020](ADR-020-sensor-and-ram-grid.md)'s grid. **Changes no behavior and nothing on the wire**: every message the server sends is the same, byte for byte, which the digests below show. It changes what `--measure ... mining` measures.

## Context

At 400 sessions the server's tick p50 was about 1.1 ms before the Miners (ADR-024's *before* column) and 3.8 to 5.7 ms once every player had two (ADR-024, ADR-031). ADR-031 stopped sending other players' docked Miners, which brought the bytes back to near their old figure but hardly moved the tick. It guessed that `ResolveRams` visiting the 800 docked Miners in the berths' cells was the rest, and left it unmeasured.

ADR-031's `mining` row also measured something the game would not see: every session sent both Miners to the one rock nearest the dock.

## The profile, before anything was changed

**Method.** A copy of the tree outside the repository with steady-clock timers round each phase of `FlightServer::Tick` and of `SendSnapshots`, built and run as the measurement below (g++ `-O2 -DNDEBUG`, `--measure 400 <layout> loopback 10 [mining]`), summed over the 600 measured ticks and divided by 600: the mean cost of a phase per tick, snapshot ticks (one in three) included. One run each, before then after, back to back; `uptime` before them gave load averages of 2.38, 2.21, 2.68 and after them 1.20, 1.82, 2.48. Timers add a little to each phase; read the shares. `RefreshCoverage` runs inside `PassOn` (the first to ask in a tick builds it) and is shown apart as well. "Pairs tried" counts the pairs `ResolveRams` looked at before deciding whether they collide.

| Phase, µs a tick (docked Miners) | Clustered before | Clustered after | Spread before | Spread after |
|---|---:|---:|---:|---:|
| `ReadCommands`, `RemoveDeparted` | 122 | 109 | 120 | 135 |
| Belt step, `ReturnShips` | 5 | 5 | 5 | 4 |
| Shots in flight, strikes, `RemoveDestroyed` | 557 | 544 | 1,019 | 1,061 |
| Players' commands and flying | 173 | 162 | 218 | 250 |
| Drones' orders | 37 | 35 | 53 | 56 |
| `WorkMiners` | 55 | 51 | 53 | 56 |
| Flying the drones and Miners | 388 | 356 | 304 | 356 |
| **`ResolveRams`** | **2,597** | **194** | **2,846** | **223** |
| Shields, `RemoveDestroyed` | 7 | 4 | 7 | 6 |
| `PassOn` (with `RefreshCoverage`: 66, 65, 104, 104) | 648 | 550 | 355 | 361 |
| Snapshots: each ship's records | 93 | 87 | 97 | 103 |
| Snapshots: `ReachOfContacts` | 22 | 6 | 196 | 122 |
| **Snapshots: `UpdateSensed`** | **474** | **249** | **731** | **587** |
| **Snapshots: each player's ship list** | **600** | **185** | **689** | **358** |
| Snapshots: building, encoding and sending each message | 1,730 | 1,691 | 1,031 | 1,077 |
| **The tick** | **7,509** | **4,227** | **7,724** | **4,755** |
| Pairs tried by `ResolveRams` a tick | 352,045 | 26,472 | 332,480 | 10,408 |

What it said:

- **`ResolveRams` was a third of the tick**, 2.6 to 2.8 ms of about 7.5, and almost all of a tick that sends no snapshot, which is two ticks in three and so what the p50 reads. Every player's two Miners wait at the same two berths, 2.5 tiles apart, each in one of the grid's cells (1 tile a side, twice the Destroyer's half side). Each of the 800 found the 399 others at its berth, sorted them with the moved ships, and tried each pair; with the fight's pairs that was 330,000 to 350,000 pairs a tick, nearly all of them skipped: the berths are inside the Starbase's safe zone, where `CanDamage` turns every pair down, and two Miners never ram (ADR-031). ADR-031's guess was right.
- **Each player's sensing went through every ship, docked Miners included, and then dropped them.** `UpdateSensed` worked out every player's list from all 1,200 ships, and in Clustered every player's side senses the dock, so each list held about 1,000 ships of which ADR-031's filter then dropped about 800 in a second pass. Together that was 1.1 to 1.4 ms a tick, 3.2 to 4.3 ms on a snapshot tick.
- **The rest grows with the 800 more ships, as it should.** Flying the Miners, the shots' scan of every ship's square (ADR-020's `MayReach`), the coverage built from every ship: each is a few hundred µs at most. Building, encoding and sending each player's message is the biggest phase left, and it follows the bytes, which ADR-031 had already brought back to near their old figure.

With the Miners at work (`mining`, below) the profile had the same shape: `ResolveRams` 2.5 and 2.8 ms (Clustered and Spread), from the 454 Miners hauling home in a stream outside the safe zone, every pair of them tried and skipped by the Miners' rule.

## Decision

**1. `ResolveRams` leaves out of its grid the pairs it would skip anyway.** Two grids are built where there was one, both with ADR-020's cell size:

- one of every ship that **starts the rams outside a safe zone**, and
- one of those that are **not Miners**.

A ship that starts inside a safe zone is not looked for and looks for nobody (it is skipped as the first of a pair while it has not moved). A Miner looks only in the second grid. Nothing else changes: the pairs are taken in the full double loop's order, a moved ship is still tried against every later ship and by every ship, and every pair is still judged by the same tests.

Why the pairs left out are exactly pairs that changed nothing: the loop skips a pair, without touching either ship, when either ship's standing is in a safe zone (`CanDamage` is false both ways) or when both are Miners. A ship's standing is worked out again only when a pair it is in is pushed, and a pair with a ship in a safe zone is never pushed, so a ship that starts there stays there, unmoved and with the same standing, for the whole of `ResolveRams`. And a Miner is always a Miner. So every pair the grids no longer offer is a pair the loop would have skipped, and skipping it earlier changes no push, no stop, no damage and no event. A ship that is pushed *into* a safe zone is unchanged too: it is a moved ship, tried against every later ship as before, and its pairs fail `CanDamage` as before.

**2. `SendSnapshots` senses the docked Miners apart.** The contacts every player's sensors are run against are now the ships that are not docked Miners. Each player's own docked Miners (at most two) are run through `UpdateSensed` on their own, with the same reach, hysteresis and lost-ship observer, and the two lists are merged in id order. Another player's docked Miner is never offered, so the second pass that dropped them is gone, and each player's ship list is built in one pass along the ships as before.

This gives the same list because `UpdateSensed` decides on each contact by itself, from its reach (which depends on its position and the side's observers, not on what else is in the list) and the player's previous list. Leaving a contact out of the list changes no other contact's answer. The list ADR-031 kept was: every non-docked ship the sensors gave, plus the player's own docked Miners the sensors gave. That is the merged list here. The observers are unchanged: docked Miners still sense for their side (ADR-031).

**3. `--measure ... mining` spreads the Miners over the belt** (`InterstellarOutpost/MeasureRun.cpp`, `OrderMinersToMine`). Session *i*'s two Miners both get a `MineOrder` for the rock at index *i* modulo the rock count, in the order the rocks entered the belt (`BeltSimulation::Rocks()`), as the belt stands when the order is given. It is given each tick until every session's Miners are in the sector and have it (from the first tick or two, inside the warm-up), as before. The belt starts from `MVP_BELT_SEED` and the sessions connect on fixed ticks, so a run gives the same orders every time; the digests below repeat. **The one-rock mode is replaced, not kept**: keeping it would have needed a second argument word, its parsing and its usage text, for a load the game does not produce. `--measure` no longer calls `NearestRock`; the server still does.

**What the spread measurement measures.** Counted with the same profiling copy, at 400 sessions the 15 start rocks hold about 2,790 ore and 800 Miners cut 8,000 ore a second, so **the belt is cut out within two seconds of the Miners reaching it**. The Miners reach the belt about 7 s into the warm-up (tick 420), and by tick 540 the belt is empty and every Miner is hauling home. Over the measured ticks (601 to 1,200), on average 454 Miners are hauling home and 345 are docked, waiting for a rock; none is cutting. At tick 1,200 one rock enters and all 800 set out for it. So the `mining` row is 800 Miners flying the haul in from every part of the belt and docking: the traffic of a busy sector, not a sector of Miners at work. The one-rock mode measured much the same (an average of 459 hauling and 339 on their way to the rock, 1 cutting), from a single point instead.

## Proof that nothing changed

ADR-020's method: a copy of the tree outside the repository whose `CountingTransport::Send` hashes every message the server sends, in order, with 64-bit FNV-1a (each byte, then 0xFF after each message), and prints the hash, the message count and the byte count at the end of a `--measure` run of 10 simulated seconds, warm-up included. *Before* is the tree with only the measurement's change (step 3 above), *after* is this commit. **Every digest is identical:**

| Sessions | Layout | Miners | Digest, before and after | Messages | Bytes |
|---:|---|---|---|---:|---:|
| 25 | clustered | docked | `45449f13c6fd5c76` | 10,025 | 10,043,100 |
| 25 | clustered | mining | `1c7a63b5d63606fa` | 10,045 | 24,175,005 |
| 25 | spread | docked | `8c46e0f4944cbec2` | 10,025 | 3,656,335 |
| 25 | spread | mining | `2e18558d10c5167c` | 10,045 | 17,732,020 |
| 100 | clustered | docked | `ef19e6f7dc20fc2b` | 40,100 | 120,903,500 |
| 100 | clustered | mining | `d37da484211a3a96` | 40,289 | 320,310,275 |
| 100 | spread | docked | `9fa82bd39868a815` | 40,100 | 69,332,066 |
| 100 | spread | mining | `c3ef220cd62e04a8` | 40,289 | 268,737,731 |
| 200 | clustered | docked | `5048cee53a6aebba` | 80,200 | 450,421,200 |
| 200 | clustered | mining | `730292d1de8ff8b4` | 80,563 | 1,216,588,995 |
| 200 | spread | docked | `5e291d67e2754bcd` | 80,200 | 343,014,376 |
| 200 | spread | mining | `58b2a34c18c8fa92` | 80,563 | 1,109,182,171 |
| 400 | clustered | docked | `c59510ecb7bd36b5` | 160,400 | 1,759,368,400 |
| 400 | clustered | mining | `63f76441470500eb` | 161,149 | 4,763,781,875 |
| 400 | spread | docked | `f19fa7cd95747f3a` | 160,400 | 1,817,750,662 |
| 400 | spread | mining | `59d5d90ea0aafb21` | 161,149 | 4,822,164,137 |

The old one-rock load, which puts hundreds of Miners on top of each other outside the safe zone, was hashed too, with the head of the branch before this change (`6648a5b`) against the same tree with only this change's `FlightServer.cpp`: identical at 100 and 400 sessions in both layouts (`27b2de3263d3fdf9`, `1a3ec4bcdd47ace6`, `6b686bf4b0f5c433`, `bcbfaa2b9db74daf`). The runs have the sessions fighting, ramming and being destroyed (ADR-016), drones attacking, and Miners undocking, hauling and docking, so a change in who senses what, in a ram or in a shot would show; the hash does not cover what a snapshot does not carry.

## Before and after

**Method.** ADR-031's: Linux container, 4-core Intel Xeon at 2.10 GHz, g++ 13.3 `-O2 -DNDEBUG`, `MeasureRun.cpp` and the portable sources against a throwaway `main` kept outside the repository, QUIC stubbed out, `--measure 400 <layout> loopback 10 [mining]` (600 ticks of warm-up, then 600 measured), unpaced. *Before* is the tree with only the measurement's change, so both columns run the spread `mining` load; *after* is this commit. Three batches; each ran, for every cell, before then after. `uptime` before the batches gave load averages of 1.80, 4.05, 3.35; 1.14, 3.12, 3.08; and 1.02, 2.49, 2.86 (1, 5 and 15 minutes): the machine was shared, less busy than for ADR-031. Each figure is the median of the three runs, with the lowest and highest in brackets. The bytes and the ships sensed were the same in every run of a cell, before and after.

| Layout | Miners | Tick p50 µs, before | Tick p50 µs, after | Tick p99 µs, before | Tick p99 µs, after | Snapshot bytes a session a second | Ships sensed a snapshot |
|---|---|---:|---:|---:|---:|---:|---:|
| clustered | docked | 3,945 (3,836–4,123) | 2,074 (1,883–2,995) | 14,825 (14,086–15,571) | 9,630 (9,025–13,915) | 207,499 | 200.2 |
| spread | docked | 5,209 (4,811–6,686) | 2,359 (2,292–2,474) | 17,875 (14,482–19,415) | 10,302 (9,146–10,826) | 233,789 | 337.1 |
| clustered | mining | 5,148 (4,890–5,155) | 2,094 (2,006–2,287) | 18,753 (15,043–19,435) | 16,940 (16,460–16,970) | 480,398 | 655.0 |
| spread | mining | 5,379 (5,284–5,700) | 2,567 (2,262–2,750) | 18,528 (18,491–20,003) | 16,597 (15,831–18,008) | 506,688 | 791.9 |

For reference, the tree before the Miners (`03a9aa4`, the parent of the Miners' commit `34f49f6`: ADR-024's *before*), run straight after the batches (load 1.20, 1.82, 2.48), three runs each and not interleaved with the above: clustered p50 1,433 (1,202–1,584) and p99 8,581 (7,434–8,853), 185,234 bytes; spread p50 1,200 (1,169–1,289) and p99 6,881 (6,250–7,123), 201,924 bytes.

What the figures say:

- **The p50 halves in every cell**, to 2.1 to 2.6 ms: the ticks without a snapshot lost `ResolveRams`' 2.6 ms. It does not reach the 1.2 to 1.4 ms of the tree before the Miners. What is left is what 800 more ships cost a tick in the phases that are linear in ships: flying them, the shots' scan of every ship's square, and the coverage built from every ship.
- **Docked, the p99 falls by a third or more**, to 9.6 and 10.3 ms, against 8.6 and 6.9 before the Miners: the snapshot tick lost both the rams and the second sensing pass. One 16.7 ms frame holds a snapshot tick of either layout.
- **Mining, the p99 hardly moves** (18.8 → 16.9 ms, 18.5 → 16.6 ms). The snapshot ticks are the messages: with 454 Miners hauling across the sector every player senses most of them, the bytes are 480 to 507 KB a session a second, and building, encoding and sending them is 2.2 ms a tick on average in Clustered, 6.7 ms on a snapshot tick. That is the bytes, not the server's bookkeeping; it falls only if fewer ships are sent (see "Left open").

## What this forecloses

- **The ram grid's shortcuts are tied to two rules**: a ship in a safe zone neither rams nor is rammed (ADR-017), and two Miners never ram each other (ADR-031). If either rule changes (a safe zone that still separates ships, a kind of Miner that rams Miners), `ResolveRams`' two grids change with it, or the pairs they leave out are silently lost. The comment in `ResolveRams` says so, and the tests that pin each rule would fail first: `ShotsAndShipsPassThroughAShipInASafeZone`, `TwoPlayersMinersPassThroughEachOtherAndTakeNoDamage`, `AFrigateStillRamsAndDamagesAnotherPlayersMiner` and the new `AFrigateMadeBeforeTheMinerItRamsStillRamsIt`.
- **The docked Miners' separate sensing assumes that what a player senses is decided ship by ship.** A sensor rule that looked at the whole list at once (a cap on ships sent, a priority) would have to see the docked Miners again.
- **`--measure mining` no longer reproduces ADR-024's and ADR-031's `mining` rows**: those were measured with every Miner sent to one rock. Their docked rows still compare.

## Left open

- **Shots still scan every ship, docked Miners included.** The shots' phase is 0.5 ms a tick in Clustered and 1.0 to 1.1 ms in Spread. A ship in a safe zone cannot be struck, but `LaserShots::Step` also finds each shot's shooter in that list to learn whether it has entered a safe zone, so taking the docked Miners out of it is a change to `LaserShots`, not a filter in the server; not done.
- **Docked Miners are flown every tick** (0.36 ms a tick for 800). Not flying a ship that is holding still at its berth would be a behavior question (drift, a push from a rock) and was not tried.
- **What a player senses of other players' Miners in the belt** is now the cost that remains at a snapshot tick with Miners at work (the mining rows' p99). Sending fewer of them (a smaller sensor group, ADR-020's open item, or quantized records, ADR-010) was put to the owner, who answered **not now** (`MVP-Mining.md` §0, item 21).
- **The belt cannot feed 400 players' Miners**, and it does not have to. It holds about 2,800 ore at the start and refills one rock every 20 s, which is about one Miner's cutting; 800 Miners empty it in two seconds and then wait. The owner's answer (`MVP-Mining.md` §0, item 20): players will get their own station and an area around it, with its own asteroids, so many players' Miners at one belt is not a case to support. The `mining` rows above are a stress case, not a target; a realistic measurement is one belt per claim, and waits for how claims are laid out.

## Verification

All on Linux: the repository's portable code and every test suite, built with g++ and with clang++, and with g++ under AddressSanitizer and UndefinedBehaviorSanitizer; clang-tidy over `FlightServer.cpp` and `MiningTests.cpp`; `Build/CheckFormat.py` and `Build/CheckProjectFiles.py`; `MeasureRun.cpp`, which is Windows-only, compiled syntax-only with MinGW. The digests and timings above. The two new tests pin the paths the change added (a Frigate made before the Miner it rams, found from the Frigate's side; a snapshot's ships in id order with the player's own docked Miner between ships everyone is sent); since the change keeps behavior, they pass on the tree before it as well. **Not built with MSVC and not run on Windows**; the owner's Release figures replace these.
