# ADR-033 — A shot meets a box the size of the drawn hull, and the server rewinds the ships to where the shooter's client drew them

**Status:** accepted, 2026-12-13, on the owner's decisions that day. Changes what a shot is tested against (ADR-007's laser, ADR-015's squares, ADR-020's cheap reject) and adds a field to `ShipCommand` (`FLIGHT_PROTOCOL_VERSION` 3). Flying, stopping at stations, ramming and everything else that uses `ShipBoundsWorld`/`ShipHalfExtentTiles` are unchanged.

## Context

The owner turned on F9's diagnostics (`MVP-Combat.md` §6). A shot fired at a drone from behind stopped at the back of its sprite and never reached its hitbox, the yellow outline drawn ahead of it. Two causes, both measured:

1. **The hitbox was far smaller than the hull.** A shot was tested against the ship's collision square: axis-aligned in the world, not turning with the ship, with a half side of 0.5 tiles for the Destroyer (which the drones are) and 0.4 for the Frigate and the Miner (ADR-015). The drawn hulls are longer than that and turn. Measured from the art with `Tools/MeasureHulls.py` (below), in world tiles from the `Pivot_D<n>` slice, the median over the 64 facings:

   | Class | Back | Front | Half width |
   |---|---:|---:|---:|
   | Frigate | 1.11 | 0.92 | 0.54 |
   | Destroyer | 1.36 | 1.23 | 0.53 |
   | Miner | 0.67 | 1.09 | 0.39 (0.38 left, 0.41 right) |

   A Destroyer seen from behind reaches 1.36 tiles back from its centre; the square stopped 0.5 short of the centre. A shot that struck the drawn tail was still 0.86 tiles from the square.

2. **Other ships are drawn about 100 ms behind the server**, plus the transport (ADR-013's `INTERPOLATION_DELAY_MS`). At the top speed of 4 tiles a second a drone's server position runs 0.4 tiles ahead of its sprite, so F9's square sat at the sprite's nose, and a shot aimed at the sprite was tested against a ship that had moved on.

The owner decided (2026-12-13):

- A shot tests against a box the size of the drawn hull that turns with the ship: a rectangle per class, back and front along the facing and a half width across it.
- Shots only. Every other use of the square stays as it is.
- The server rewinds the targets to what the shooter saw (lag compensation): each shot is tested against the other ships where the shooter's client drew them.

## Decision

**1. The hull box** (`GameCommon/HullBox.h`). `HullBox { backTiles, frontTiles, halfWidthTiles }`, one constant per class from the table above (`FRIGATE_HULL_BOX`, `DESTROYER_HULL_BOX`, `MINER_HULL_BOX`; the Miner's half width is the brief's 0.40, the mean of the measured sides being 0.395), and `ShipHullBox(ShipClass)`. A `HullPose` is a position and a `Direction`. `FirstHullEntry` is a slab test in the box's own frame: the segment's ends are carried into the frame whose axes are `DirectionVector(facing)` (along) and its perpendicular (across, the ship's right), and `FirstEntry` is run on the rectangle `{-back, -halfWidth, front, halfWidth}`. The transform is a rotation, so the fraction along the segment is the same in both frames, and every convention of `FirstEntry` carries over unchanged: a graze of a face or a corner does not count, a segment that starts inside enters at 0. `DirectionVector` is a table of unit vectors (a test holds every one to within 1e-6 of length 1), so it is used as it is, without normalizing. `HullCornersWorld` gives the four corners round the box (back-left, front-left, front-right, back-right) and `HullBoundsWorld` their axis-aligned bounds, which is the cheap reject in `LaserShots`.

**The art's axis agrees with the code's.** `Tools/MeasureHulls.py` measures each facing's hull from the baked sheets as the old scratch script did, and also the angle between the art's axis (`Gun_D<n>` minus `Engine_D<n>`, projected to the world plane) and `DirectionVector(D<n>)` as `NeuronCore/Direction.h` defines it. The largest over the 64 facings: **Frigate 3.1°, Destroyer 1.2°, Miner 6.3°**. The Miner's is over the brief's "about 6°", so it was looked into before building on it: its signed angle is +1.2° to +6.3° on every facing, median +4.3°, a constant lean rather than a facing that disagrees. The Miner's `Gun` slice is its cutter head, which sits off the hull's centreline; the axis from `Pivot` to `Engine` instead (measured in the same way, not printed by the tool) has a median of 0.0° and swings −5.9° to +5.6° with pixel rounding. The art's facing and the code's agree; the Gun point is off-centre. A 4° lean over the Miner's 1.76-tile length moves its corners by about 0.06 tiles.

**2. The history** (`GameLogic/PoseHistory.h`). The last `REWIND_MAX_TICKS + 1` frames, each every ship's `HullPose` at the end of a tick, kept in a ring whose vectors keep their capacity; ships in a frame are sorted by id (the server's ships already are: ids only grow and are never reordered), so `PoseAt(id, tick)` finds the frame by its age and the ship by halving. A tick older than the oldest frame is the oldest, newer than the newest is the newest, and an id the frame does not hold has no pose. `REWIND_MAX_TICKS` is 15 (`CombatTuning.h`): 250 ms, the draw delay's 100 and 150 of transport there and back.

**The tick alignment.** `FlightServer::Tick` runs: commands read and departures removed; `++m_tick`; the belt; `ReturnShips` (respawns placed); the shots in flight stepped against `ShotTargets()`, struck ships damaged and the destroyed removed; every ship's command chosen and flown, its gun fired against `ShotTargets()` as the step left them; rams; shields; the destroyed removed; then `RecordPoses()`, `PassOn`, and on every third tick `SendSnapshots`. Nothing moves a ship after `RecordPoses`, and `SendSnapshots` reads each ship's `flight` as it then is, so **frame T holds exactly what tick T's snapshot carries** for each ship it sends. `EachFrameOfTheShotsHistoryIsWhatThatTicksSnapshotCarried` has a snapshot sent every tick for 60 ticks and checks every other ship each one carries (a drone attacking the player, and the player's Miners) against the frame of the same tick, bit for bit, when it is recorded and again 15 ticks later, while it is still kept.

**The rewind.** A command made while the client drew the other ships at server tick `viewTick` fires in tick T with a rewind of `clamp((T − 1) − viewTick, 0, REWIND_MAX_TICKS)` (`RewindTicks`), 0 for a `viewTick` of 0. The shot keeps it in `ShotState::rewindTicks` while it flies. In every tick T′ the shot is tested (and at `Fire`, for its muzzle segment), it meets each target at frame `T′ − 1 − rewind`. With a rewind of 0 that is frame T′ − 1: where the ships stood at the end of the tick before, which is where they stand when the tick's shots are tested, because nothing moves a ship between `RecordPoses` and the next tick's shot step except a placement (below). So **a rewind of 0 is today's positions exactly**: it takes each target's pose from `ShotTarget::pose`, built from the live `ShipFlight` as the old square was (`PoseOf`), and never reads the history; only the box's shape changed. A shot rewound _r_ ticks reaches the frame the client drew when its command was made, `viewTick`, in the tick it fires, and stays _r_ ticks behind the ships for the rest of its flight, which is what the client shows: the shot is drawn on the same delayed clock as the ships.

**What is rewound and what is not.** The set of targets is decided now: a ship destroyed or gone since the frame cannot be struck, the shooter is never struck, and `CanDamage` judges the shooter and the target as they are now (a ship that has since entered a safe zone cannot be struck where it stood outside it). Only where each hull stands is rewound. A ship with no pose in the history is passed by. Stations do not move and rocks drift slowly; neither is rewound. `LaserShots` knows a `PoseHistory` and a tick through `ShotScene`, not `FlightServer`. A shot that strikes still ends `LASER_HIT_STANDOFF_TILES` short of the face it entered.

**Players' shots only.** A drone and a Miner choose their commands from the server's own present, so their shots rewind 0, as `Fly`'s default does. The server rewinds a player's shot by its command's `viewTick` alone; the client's clock has no other say.

**3. A placement starts a ship's history again.** Every place the server puts a ship anywhere but where its flight took it makes a new ship with a new id (ids are never reused): a Miner's arrival and its return, a Frigate's arrival and its return, a drone's arrival (`AddDrone`, and its respawn) and a restored drone. `Displace`, the rams' push apart, is part of flight and moves a ship by the overlap. All six placements now go through `FlightServer::PlaceShip`, which calls `PoseHistory::Appear(id, pose)`: the ship stands at its placed pose for every frame recorded before the next one, so no pose from before it was placed is ever given for it, even if an id were reused, and a ship placed this tick is met where it was placed by a shot rewound into the frames before it existed. An appearance is dropped once the oldest kept frame was recorded after it. `Restore` clears the history and makes every restored ship appear. `AShipPlacedInTheSectorIsNeverMetWhereItWasBefore` runs a drone's respawn, a late player's arrival and a restore; `AShipPlacedAgainStartsItsHistoryAgain` does the same for `PoseHistory` alone.

**4. The command carries its view.** `ShipCommand` gains `std::uint32_t viewTick`, written after `fire`: 12 bytes a command instead of 8, 240 bytes a second more from each client at 60 commands a second. `FLIGHT_PROTOCOL_VERSION` is 3, so a version-2 client is refused at its hello, and a version-2 command, 8 bytes, does not decode. The client's frame records `ViewTickOf(DrawTick)` (`std::round`, 0 until there is a draw tick of 1 or more), the tick it drew the other ships at; the next command sent takes the last frame's. `SimulatedSession`, which the `--measure` run uses, keeps no timeline: it sends its newest snapshot's tick less `INTERPOLATION_DELAY_TICKS`, or 0, so a measurement rewinds as players' shots do.

**5. F9 shows the box the shot meets.** `FlightServer::DebugShotHulls(frameTick)` replaces `DebugShotTargets`: each ship's id and its hull box's four corners at the frame named, where the history has it, and where it stands otherwise. The client names `round(DrawTick)` for the frame it is about to draw, so each yellow outline sits where a shot fired now would meet the ship, which is on its sprite; that is how the owner can see this worked. `ShotDiagnostics` outlines any four corners (`AppendQuadOutline`; the square's outline is now that of its corners).

**6. The client's predicted shot vanishes at the same box.** ADR-013's own shot, drawn in the present before the server has spoken, used to be hidden for the eye where it touched an enemy's square as drawn; with the box larger it would have been seen flying into the stern and on to the square. It is now hidden where its last tick of flight (`FirstHullEntry` from one tick back to where it is drawn) enters an enemy's hull box at the pose the enemy is drawn at, which is the frame the server rewinds that shot to. The server still alone decides damage.

**Cost.** The history holds 16 frames of 16 bytes a ship (`ShipPose`: a 4-byte id, two floats, a one-byte facing, padded; `sizeof` measured with g++ on x86-64). At the measurement's 1,200 to 1,300 ships that is 16 × 1,300 × 16 B ≈ 330 KB once each frame's vector has grown, computed. Recording a frame copies every ship's pose once a tick (measured below).

**The cheap reject is shared.** Before, `ShotTarget` carried each ship's square, so the test every shot makes against every ship (ADR-020's `MayReach`) read bounds the server had worked out once. A hull box's bounds depend on the pose, and a rewound shot's pose on its rewind, so `LaserShots` now works out a ship's bounds for a rewind the first time a shot asks for them and keeps them, 20 bytes a ship, for the shots after it (`ShotBounds`): within one `Step` for every shot in flight, and, through the `ShotBounds` the server passes in `ShotScene`, for every shot fired in one tick. The shared bounds are for the ships and the tick they were worked out for; another tick, or another list of ships, starts them again, and the server also forgets them each time it takes the targets. A ship in a safe zone is passed over before its bounds are worked out, since no shot strikes it; the rest of the zone rule is asked only of the ships a shot passes near, as before. Without this, in single instrumented runs at 400 sessions: looking up every ship's pose for every shot took the shots' phase of the tick from 0.54 to 1.04 ms (Clustered), and working the bounds out afresh for each shot fired took the firing from 0.09 to 0.65 ms once the Miners were out on the belt (Clustered, `mining`).

## Measurement

**Method.** ADR-032's: Linux container, 4-core Intel Xeon at 2.10 GHz, g++ 13.3 `-O2 -DNDEBUG`, `MeasureRun.cpp` and the portable sources against a throwaway `main` kept outside the repository, QUIC stubbed out, `--measure 400 <layout> loopback 10 [mining]` (600 ticks of warm-up, then 600 measured), unpaced. *Before* is `dd7ce5a`, the parent of this change; *after* is this change. Three batches; each ran, for every cell, before then after, and then the same two trees again with ADR-032's steady-clock timers round each phase of `FlightServer::Tick` (summed over the 600 measured ticks and divided by 600), a timer round `RecordPoses`, and counters of the shots in flight and fired. `uptime` before the batches gave load averages of 5.08, 5.12, 4.41; 1.18, 3.21, 3.79; and 1.01, 2.20, 3.29 (1, 5 and 15 minutes), and 1.00, 1.60, 2.82 after them. Each figure is the median of the three runs, with the lowest and highest in brackets.

**The two trees do not play the same game**, so the columns are not a like-for-like cost. The simulated players' shots now strike more often and sooner: in Clustered 67 shots are in flight a tick instead of 215, in Spread 243 instead of 313, with about the same number fired (15.6 against 16.3 a tick in Clustered, 7.9 against 8.8 in Spread). More ships are destroyed, so fewer are sensed and the snapshots are smaller. The counts, the bytes and the ships sensed were the same in every run of a cell.

| Layout | Miners | Tick p50 µs, before | Tick p50 µs, after | Tick p99 µs, before | Tick p99 µs, after | Snapshot bytes a session a second, before / after | Ships sensed a snapshot, before / after |
|---|---|---:|---:|---:|---:|---:|---:|
| clustered | docked | 2,039 (1,852–2,451) | 1,695 (1,690–2,408) | 9,988 (8,884–11,956) | 8,693 (8,448–14,724) | 207,499 / 189,808 | 200.2 / 191.2 |
| spread | docked | 2,791 (2,338–3,358) | 2,238 (2,208–3,077) | 10,645 (9,480–13,063) | 9,486 (7,890–10,846) | 233,789 / 210,786 | 337.1 / 310.3 |
| clustered | mining | 1,885 (1,834–2,389) | 1,727 (1,692–2,149) | 15,032 (14,344–19,253) | 15,021 (14,287–16,438) | 480,398 / 462,707 | 655.0 / 646.0 |
| spread | mining | 2,245 (2,183–2,270) | 2,528 (2,215–2,667) | 14,892 (14,632–15,542) | 15,510 (12,935–16,309) | 506,688 / 483,685 | 791.9 / 765.1 |

| Phase, µs a tick | Clustered docked, before / after | Spread docked, before / after | Clustered mining, before / after | Spread mining, before / after |
|---|---:|---:|---:|---:|
| Shots in flight stepped, struck, removed | 510 / 208 | 978 / 1,114 | 484 / 241 | 1,051 / 1,197 |
| Players' commands and flight, their guns fired | 153 / 145 | 218 / 226 | 88 / 108 | 118 / 133 |
| `RecordPoses` | – / 5.2 | – / 8.9 | – / 5.4 | – / 7.5 |
| Shots in flight, a tick | 215 / 67 | 313 / 243 | 215 / 67 | 313 / 243 |
| Tick, all phases | 3,928 / 3,132 | 4,276 / 4,218 | 4,817 / 4,074 | 5,609 / 5,227 |

**What it shows.**

- **A shot in flight costs 1.3 to 1.5 times as much to step**: 2.4 against 3.1 µs (Clustered, docked) and 3.1 against 4.6 µs (Spread, docked), the phase divided by the shots stepped. Every shot still visits every ship; it now reads the ship's bounds from the shared table instead of from the target itself, and sweeps a rotated box. Because shots end sooner, the phase is smaller in Clustered and 14 % larger in Spread.
- **Recording the poses costs 5 to 9 µs a tick**, about 0.2 % of the tick.
- **The tick's p50 is within the runs' spread in every cell**, lower in three and higher in one; nothing here says the change costs a frame's budget. These figures are from a shared Linux container; the owner's Release figures on Windows replace them.

## What this forecloses

- **A client can claim up to 250 ms of rewind**, and the server grants it. A target can be struck up to that long after it reached cover or left the line of fire, as the shooter saw it. A client that claims more is held to 250 ms; one that claims a view newer than the server's is held to none. A dishonest client can always claim the full 250 ms; it cannot reach further.
- **The zone rule stays present-tense.** A ship that has entered a safe zone cannot be struck where it stood before it did, though the shooter still sees it outside, and a shooter that has entered one does no damage with a shot already in the air (as before).
- **Rams keep the square.** A ship can be shot where it cannot be rammed and rammed where it cannot be shot: a shot meets the hull box, a ram meets the collision square, and the two disagree by up to the box's back (1.36 tiles for a Destroyer, against a square's 0.5).
- **A repeated command repeats its view.** When a command is late the server repeats the last one, `viewTick` and all, so its shots are rewound one tick further for each repeat, up to the cap. A fresh command resets it.
- **A ship that has just been placed is met where it was placed** by a shot rewound to before it existed: a respawned drone or an arriving player can be struck at the arrival point by a shot aimed where the shooter had not yet seen anything.

## Left open

- **Rewound rocks.** A rock drifts with the belt at `BELT_DRIFT_TILES_PER_SECOND`, 0.1 tiles a second, so a full rewind would move it 0.025 tiles; not done.
- **A hull shape other than a rectangle.** The Miner's hull is wider at its cutter than at its tail, and every hull is narrower at its ends than its middle; a rectangle covers the corners a sprite leaves empty.
- **The cap tuned on Windows over QUIC.** 15 ticks was the brief's figure for 100 ms of draw delay and 150 ms of transport; it is 30 ticks now (see *Amended 2026-12-13* below). Measured round trips over the real transport still decide it.

## Verification

All on Linux: the repository's portable code and every test suite, built with g++ and with clang++, and with g++ under AddressSanitizer and UndefinedBehaviorSanitizer; clang-tidy over every portable `.cpp` this change touched; `Build/CheckFormat.py`, `Build/CheckProjectFiles.py`, `Tools/BakeSprites.py --check` and `Tools/MeasureHulls.py Frigate Destroyer Miner`; `GameApp/FlightScene.cpp` and `InterstellarOutpost/Main.cpp`, which are Windows-only, compiled syntax-only with MinGW, with and without `_DEBUG`. **Not built with MSVC, not run on Windows, and F9 not looked at**: whether the yellow outlines now sit on the sprites is the owner's check.


## Amended 2026-12-13: the cap is 30 ticks, 500 ms

`REWIND_MAX_TICKS` goes from 15 to 30 on the owner's decision of 2026-12-13, made with [ADR-038](ADR-038-no-fire-in-safe-zones.md). F8's 200 ms setting delays each direction by 200 ms and the client draws the other ships a further 100 ms behind its newest snapshot, so a player on it sees ships about 500 ms behind the server; a 250 ms cap held its shots to half of that. A simulation of the real client and server loop at that setting, with the 15-tick cap, had 41 to 46 of about 80 visual hits miss. At 30 ticks that setting is rewound fully. The body above is as it was written; where it says 15 ticks or 250 ms, read 30 and 500 ms. What it forecloses grows with it: a target can be struck up to 500 ms after it reached cover, and a dishonest client can claim that much.

**The history's memory.** 31 frames (`REWIND_MAX_TICKS + 1`) of 16 bytes a ship (`sizeof(ShipPose)`, as measured above) for 1,300 ships: 31 × 1,300 × 16 B = 644,800 B, about 645 KB once each frame's vector has grown, computed the way the 330 KB above was.

The *Left open* item on the cap is amended in place: it stays open for the measurement over QUIC, at 30 ticks.
