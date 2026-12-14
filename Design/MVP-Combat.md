# MVP 2 — Fight in a shared sky

**Status: the owner settled the slice's open questions on 2026-12-12 (§0) and started the build the same day, in five steps. Step 1, entities and the sector snapshot (§2), is built: [ADR-010](ADR/ADR-010-entities-and-sector-snapshot.md), which records where it departs from §2. Step 2 is orders and the drones (§4), moved ahead of damage because damage needs an enemy to test it on; it is built: [ADR-011](ADR/ADR-011-orders-and-drones.md), which measures the leash from the patrol route. Step 3, damage (§3), is built: [ADR-012](ADR/ADR-012-damage-and-ramming.md), which makes the zone rule and rams precise. Step 4, prediction, the delayed timeline and the debug delay (§5, §6), is built: [ADR-013](ADR/ADR-013-prediction-and-delay.md). Step 5, the combat effects (§1, §3), is built: [ADR-014](ADR/ADR-014-combat-effects.md). What remains is §8's check on the owner's machine.**

The second playable build: **the Frigate fights a handful of enemy ships that the server flies, takes damage, is destroyed and comes back.** It is the smallest slice that is both a game and a real test of the architecture the settled Play section asks for: a pilot who also commands, PvE and PvP by zone, a persistent universe, and hundreds of players on one server. It builds nothing that the destination would tear out:

- **Every ship is an entity** with an id, and the client receives one sector snapshot that the server filters per player, so hundreds of players is a matter of tuning the filter, not changing the protocol.
- **Snapshots go out less often than the tick**, and the client draws other ships smoothed between them, so the client is ready for a network it doesn't have yet.
- **The in-process transport can add delay and jitter**, so the smoothing and the client's prediction of its own ship are tested before the network split, not discovered by it.
- **Enemy ships are flown by orders** — move to, attack, follow — that become ship commands, the same commands a player sends. Fleet command later is "let the player give those orders", not a second game.

The markers are those of [`MVP-Flight.md`](MVP-Flight.md): **settled** parts carry the owner's date, **proposed** parts are Claude's engineering design and become an ADR in the commit that builds them (AGENTS.md §6). Everything in `MVP-Flight.md` that this file does not replace still holds: the throttle-and-turn flight, the laser, the station field, blocking, draw order, the camera and the view.

---

## 0. Owner's decisions — *settled 2026-12-12*

1. **The enemy is drawn with the Destroyer, as a stand-in.** The six `Alien-Test*` sheets have no directions, no `Idle`/`Engine` tags and no `Pivot`/`Gun` slices, and "Do aliens rotate?" stays open in `Design.md`. Since `24676c3` the Destroyer has all 16 facings with every tag and slice, so a drone is drawn exactly as the Frigate is. It reads as a different ship without faction recolouring. Its hull is about the Frigate's size at 640 × 360 (39 × 35 px against 43 × 34), so it gets the same collision square and the small effects. *Since master's redraw (`65ed58f`) it is the larger ship. On 2026-12-12 the owner chose to size its collision square and its effects to its art: [ADR-015](ADR/ADR-015-ship-sizes.md).*
2. **Shields are in** (§3). Ships have shields (`Design.md`), and `Effect-Shield-Small|Medium|Large` each have a `Hit` tag.
3. **The field is one PvE zone.** The zone rule is built and unit-tested with a PvP zone too, but PvP needs a second human, and the in-process build has one window. *MVP 3 replaced it: the sector is PvP with a safe zone round the Starbase, [ADR-017](ADR/ADR-017-safe-zone.md).*
4. **No hull or shield readout.** The two damage stages and the shield bubble are the feedback. Telling 40 % from 60 % hull is the known cost. *Superseded on 2026-12-13: the owner asked for the sample screen's HUD, whose ship panel shows hull and shield as bars with their points ([`HUD.md`](HUD.md) §5, [ADR-021](ADR/ADR-021-hud-and-directwrite-text.md)).*
5. **Ramming does damage** (§3). Ships that can damage each other collide, stop and both take damage from the speed they met at. Ships that can't, pass through each other.

---

## 1. Scope — *proposed*

| | |
|---|---|
| Player | The Frigate as in MVP 1, now with **hull and shield**. Destroyed at zero hull; back after `RESPAWN_TICKS` at the start point, arriving by FTL jump. |
| Enemies | **Four drones**, flown by the server (§4), on patrol routes through the field. Drawn with the **Destroyer** as a stand-in (§0). They attack a player who comes within range and give up when the player is out of reach or destroyed. Destroyed drones return after `DRONE_RESPAWN_TICKS`. |
| Weapon | **The laser** from MVP 1, unchanged in feel, now **stopping on ships and doing damage** (§3). |
| Ramming | Hostile ships **collide and both take damage** (§3). |
| Damage shown | **Two damage stages** (`Effect-Damage`, `Light_Loop` and `Heavy_Loop`) at the hull's `Pivot_D<n>`; **shield hit** (`Effect-Shield-Small`, `Hit`); **destruction** (`Effect-Explosion-Small`, `Explode`, then `Effect-Debris`, one of `Drift_A|B|C`); **arrival** (`Effect-FTL-Small`, `JumpIn`). The Frigate counts as small; relative sizes are still open in `Design.md`, so this is the slice's assumption, not a decision. |
| Zone | One zone, **PvE**, covering the field. *MVP 3 replaced it: PvP outside a safe zone round the Starbase ([ADR-017](ADR/ADR-017-safe-zone.md)).* |
| Network | Still in process (ADR-006), with **injectable delay and jitter** on the transport (§6). |

**Out:** persistence, accounts, the network split over MsQuic, fleet command for the player, faction recolouring, the other weapons, HUD and UI, audio, sectors, a second human client.

---

## 2. Entities and the sector snapshot — *built; [ADR-010](ADR/ADR-010-entities-and-sector-snapshot.md)*

**Entities.** Every ship on the server is an entity with an `EntityId` (`std::uint32_t`), allocated in order and never reused while the server runs. A ship has a **controller**: a connection (a player) or a set of orders (§4). A ship belongs to a **faction**, a small integer; this slice has two, the players' and the enemy's. The eight faction colours and their ramps stay open in `Design.md`; nothing here draws by faction yet.

**Commands.** `ShipCommand` gains a `sequence` (`std::uint32_t`), counted up by the client once a tick. The server queues each connection's commands and applies **one per tick, in order**. If the queue is empty it repeats the last command; if more than `COMMAND_QUEUE_LIMIT` are waiting, it drops the oldest. Each player's snapshot says which sequence was the last applied, which is what the client's prediction needs (§5).

**The sector snapshot** replaces `ShipSnapshot` and `ShotSnapshot` with one message kind, sent to each player every `SNAPSHOT_INTERVAL_TICKS`:

| Part | Contents |
|---|---|
| Header | Server tick; the last command sequence applied for this player; the player's own `EntityId`. |
| Own ship | Its **whole** flight state: position, set speed, facing, and the turn timer. The client can't rebuild a ship it predicts from position and velocity alone. |
| Ships in range | Per ship: id, faction, hull and shield as whole percentages, position, velocity, facing, and flags (thrusting, damaged light/heavy). About 25 bytes each. |
| Events since the last snapshot | `ShotFired` (shot id, shooter id, the shooter's command sequence, tick, origin, heading), `ShotEnded` (shot id, where, and why: station, ship, shield, expiry), `ShipDestroyed` (id, where), `ShipArrived` (id, where). |

**Shots are sent once, not every tick.** A shot flies straight at a fixed speed, so its spawn event lets the client draw it all the way to its `ShotEnded`. MVP 1 sent every shot to every pilot every tick; that was fine for one pilot and would not survive hundreds.

**Sensors decide what a player is sent** (`Design.md`): the ships within `SENSOR_RANGE_TILES` of any ship the player or an ally controls, and the events that happened within that range. In this slice the players are each other's allies and the drones are not. Stations are the sector's map, which every player knows, and are not filtered. A ship that has come into range stays until it is beyond `SENSOR_RANGE_TILES + SENSOR_HYSTERESIS_TILES`, so a ship on the edge doesn't flicker. A ship that leaves range simply disappears; a last-known marker is a later decision. The 48 × 48 field and the open space round it are this slice's sector. Zoomed all the way out the player sees an area the field's size round their ship, and in it only the ships their sensors reach. That is the point of the filter: it is what keeps a zoomed-out player with hundreds of others in the sector from being sent all of them. The search is a plain loop over ships. A spatial grid replaces it when a measurement says it has to, not before.

| Constant | Start | Intent |
|---|---|---|
| `SNAPSHOT_INTERVAL_TICKS` | 3 | 20 snapshots a second, against a 60 Hz tick |
| `COMMAND_QUEUE_LIMIT` | 4 | About 65 ms of commands before the oldest are dropped |
| `SENSOR_RANGE_TILES` | 24 | At zoom 1.0 a 640 × 360 view reaches about 14 tiles from the ship sideways and 16 up and down; 24 adds a margin, so at the standard zoom nothing pops in at the screen's edge. Zoomed out, the edge of sensor range is visible, by design |
| `SENSOR_HYSTERESIS_TILES` | 4 | Keeps a ship on the edge from flickering in and out |

**What it forecloses.** Positions stay `float` on the wire for now. Quantizing them is a bandwidth measure for when the snapshot is measured over a real network; a quantized snapshot would be a new message kind. Events are delivered reliably because the loopback is reliable. Over MsQuic they will need a reliable stream or acknowledgements, and that is the network split's ADR to decide, not this one.

---

## 3. Damage — *built; [ADR-012](ADR/ADR-012-damage-and-ramming.md); figures to be tuned by feel*

**Hits.** A shot ends at the first thing its sweep enters: a station footprint as today, or the hull box of a ship **other than its shooter's**, which can be damaged by it under the zone rule. *Since [ADR-033](ADR/ADR-033-hull-boxes-and-rewound-shots.md) a shot no longer meets the ship's collision square: it meets a rectangle the size of the drawn hull that turns with the ship (`HullBox`, per class), and a player's shot meets the other ships where that player's client drew them, rewound up to `REWIND_MAX_TICKS` (500 ms since [ADR-038](ADR/ADR-038-no-fire-in-safe-zones.md); 250 ms when ADR-033 was written). Which ships can be struck, and the zone rule, are judged as they are now. Ramming and flying keep the square.* In a PvE zone a shot passes through ships of its shooter's faction, exactly as it does today. In a PvP zone it stops on any ship not controlled by the same player as its shooter: the shooter, and later that player's own escorts, are never hit by their own fire or rammed by each other. The rule is one function, `CanDamage(attacker, target, zone)`, in `GameLogic`. Since [ADR-038](ADR/ADR-038-no-fire-in-safe-zones.md) a ship inside a safe zone does not fire at all, so no shot leaves the gun there and the client predicts none.

**Shield, then hull.** A hit takes `LASER_DAMAGE` from the shield first. What the shield can't absorb comes off the hull. A shield hit plays `Effect-Shield-Small` round the ship; a hull hit plays the laser's `Hit`. The shield recharges at `SHIELD_RECHARGE_PER_SECOND` once `SHIELD_RECHARGE_DELAY_TICKS` have passed without a hit.

**Stages.** At or below `DAMAGE_LIGHT_PERCENT` hull the ship carries `Light_Loop` at its `Pivot_D<n>`; at or below `DAMAGE_HEAVY_PERCENT`, `Heavy_Loop`. At zero hull it is destroyed: it leaves the sector, `Explode` plays where it was, and a debris drift follows.

**Ramming.** After every ship has moved, any two whose collision squares overlap and that can damage each other under the zone rule have collided. Both take `RAM_DAMAGE_PER_TILE_PER_SECOND` times their **closing speed**: the part of their relative velocity along the line between their centres, taken before the stop. Shield first, then hull, as for the laser. Both stop, with their set speed at zero, as in a head-on stop against a station. Then they are pushed apart along the axis of least overlap until they just touch, each by half. A collision below `RAM_MIN_CLOSING_TILES_PER_SECOND` still stops and separates the ships but does no damage, so nudging forward against a ship doesn't wear both down. Ships that can't damage each other pass through each other, and the draw order puts the nearer one in front. Ramming costs the rammer as much as the rammed, by design: it is a last resort, not a weapon. Drones don't ram on purpose; their `Attack` holds off at range (§4).

**Respawn.** A destroyed player's ship comes back after `RESPAWN_TICKS` at `SHIP_START_WORLD`, at full hull and shield, with the FTL arrival effect. Nothing is lost: what death costs is a question for the persistent universe, not for this slice.

| Constant | Start | Intent |
|---|---|---|
| `FRIGATE_HULL` | 100 | |
| `FRIGATE_SHIELD` | 40 | Four laser hits |
| `LASER_DAMAGE` | 10 | Frigate against Frigate: 14 hits, about 2.8 s of fire with every shot landing |
| `SHIELD_RECHARGE_DELAY_TICKS` | 180 | 3 s out of fire before the shield comes back |
| `SHIELD_RECHARGE_PER_SECOND` | 20 | Empty to full in 2 s |
| `DAMAGE_LIGHT_PERCENT` | 66 | |
| `DAMAGE_HEAVY_PERCENT` | 33 | |
| `RESPAWN_TICKS` | 180 | 3 s |
| `DRONE_HULL` / `DRONE_SHIELD` | 60 / 0 | Six hits: a drone is a target, not a duel |
| `DRONE_RESPAWN_TICKS` | 600 | 10 s |
| `RAM_DAMAGE_PER_TILE_PER_SECOND` | 6 | Head-on at full speed, closing at 8 tiles/s: 48 each. That strips a Frigate's shield and 8 hull, and leaves a drone 12 |
| `RAM_MIN_CLOSING_TILES_PER_SECOND` | 1.0 | Below this a collision only stops the ships |

---

## 4. Orders and the drones — *built; [ADR-011](ADR/ADR-011-orders-and-drones.md)*

**An order becomes a command.** A ship flown by orders gets a `ShipCommand` every tick from an `OrderPilot` that reads its current order and the sector as the server sees it. Players and drones are then flown by the same flight model, under the same limits, through the same code: a drone can't turn faster or brake harder than a player, because it can't send anything a player can't. The orders in this slice:

| Order | The pilot's commands |
|---|---|
| `MoveTo(point)` | Turn toward the point by the shorter way, raise the speed, and lower it to arrive with zero speed. Done within `ARRIVE_TILES`. |
| `Patrol(points)` | `MoveTo` each point in turn, round and round. |
| `Attack(entity)` | Turn toward the target. Fire when it lies within half a facing step (±11.25°) of the nose and within the laser's range. Close to `ATTACK_RANGE_TILES` and hold there. |
| `Follow(entity)` | `MoveTo` a point `FOLLOW_TILES` behind the leader, again each tick. Not used by the drones; it is here because escorts are the next thing orders are for. |

**Drones.** Each drone patrols a fixed loop of points between the stations. It switches to `Attack` on a player within `DRONE_AGGRO_TILES`, and back to its patrol when the player is more than `DRONE_LEASH_TILES` from its patrol route, or destroyed. The leash is measured from the route, not the drone, which flies as fast as a player and would otherwise follow one for ever. A drone's gun cools at `DRONE_LASER_COOLDOWN_TICKS`, half the player's rate, so four of them are a fight and not an execution.

**Steering through stations.** `MoveTo` heads straight for its point and slides along whatever blocks it, as the player's ship does. The patrol points are placed so a straight line between them is clear. Path-finding round stations is a decision for when orders come from a player, who will point anywhere.

| Constant | Start | Intent |
|---|---|---|
| `ARRIVE_TILES` | 0.5 | |
| `ATTACK_RANGE_TILES` | 8 | Inside the laser's 12 tiles, so most shots that leave the gun can land |
| `FOLLOW_TILES` | 2 | |
| `DRONE_AGGRO_TILES` | 10 | About half a screen |
| `DRONE_LEASH_TILES` | 16 | Measured from the patrol route |
| `DRONE_LASER_COOLDOWN_TICKS` | 24 | 2.5 shots a second |

---

## 5. The client: prediction and smoothing — *built; [ADR-013](ADR/ADR-013-prediction-and-delay.md)*

The client today draws the server's word, a tick late, with no delay in between. With a delay it would answer W a round trip after the key went down. So the client splits into two timelines.

**The own ship is predicted, in the present.** The client keeps every command it has sent and not yet seen applied. When a snapshot arrives, it sets its copy of the ship to the server's state and replays the unacknowledged commands through the same `ShipFlight::Step` the server runs (`GameCommon`). Any difference between the two is the server correcting the client. A difference under `PREDICTION_SNAP_TILES` is blended away over `PREDICTION_BLEND_MS`; a larger one snaps. With the same code in the same executable and no delay, the difference is zero, and a test says so. Under jitter the server sometimes repeats a command because the next one hasn't arrived, and that is the correction the blend exists for.

**Everything else is drawn in the past.** Other ships, their shots and every effect are drawn at `INTERPOLATION_DELAY_MS` behind the latest snapshot, between the two snapshots on either side of that time. Position is interpolated linearly. The facing is the earlier snapshot's, so the hull never shows a facing the server never had. Shots from `ShotFired` events are drawn along their line on the same delayed clock and end at their `ShotEnded`, which has always arrived by then.

**Own shots are predicted too.** A shot that leaves the gun a round trip after Space feels broken, and whether a shot leaves is decided by the cooldown and the command stream, both of which the client has. So the client fires a predicted shot from its predicted muzzle and swaps it for the server's when the `ShotFired` with its own command sequence arrives. A predicted shot stops on stations by itself, since they don't move. It also stops, for the eye only, on a ship drawn in its path: where its last tick of flight enters that ship's hull box as drawn, the box the server tests ([ADR-033](ADR/ADR-033-hull-boxes-and-rewound-shots.md)). The server alone decides damage. *This is the piece most worth cutting if the slice runs long.* Without it the laser fires late under delay and nothing else changes.

**Collisions between ships are not predicted.** The other ship is drawn in the past, so a collision the client predicted against it would be wrong both ways: a stop short of a ship that has already moved away, or a pass through one that has moved in. The client predicts against stations only. When the server says the ship was stopped by a ram, the predicted ship has flown on into the other for up to a round trip, and is corrected back. At 4 tiles/s and a 200 ms round trip that is 0.8 tiles, under `PREDICTION_SNAP_TILES`, so it is blended back over `PREDICTION_BLEND_MS` rather than snapped. At the 400 ms round trip of the largest debug delay it snaps. That is the visible cost of ramming under delay, and it is zero at zero delay.

**The muzzle flash and engine** follow the predicted ship, as today.

| Constant | Start | Intent |
|---|---|---|
| `INTERPOLATION_DELAY_MS` | 100 | Two snapshot intervals: one late or lost snapshot doesn't stall another ship |
| `PREDICTION_SNAP_TILES` | 1.0 | |
| `PREDICTION_BLEND_MS` | 100 | |

---

## 6. Delay on the in-process transport — *built; [ADR-013](ADR/ADR-013-prediction-and-delay.md)*

A `DelayedTransport` in `NeuronCore` wraps any `Transport` and holds each message until a release time: the send time plus a delay, plus a jitter drawn from a seeded PRNG that never reorders messages. It takes its clock as a parameter, so tests step time by hand. The executable wraps both ends of the loopback in it.

**A debug key cycles the one-way delay** through 0, 50, 100 and 200 ms, with jitter of a fifth of the delay. The current setting shows in the window title. Packet loss is not simulated: the loopback is reliable and ordered, and losing messages from a reliable channel would test something that will never happen. Unreliable delivery is the network split's to design and test.

**In a Debug build, F9 shows the shots' diagnostics** over the world and under the HUD; each time they are turned on, their counts start from zero. It outlines what the server strikes shots against: each ship's hull box in yellow (`#ffff55`), the four corners of the rectangle the server tests the player's shots against, rewound to the frame the player sees ([ADR-033](ADR/ADR-033-hull-boxes-and-rewound-shots.md)), so it sits on the sprite; and each rock's circle as a magenta ellipse (`#ff55ff`), where the server has it now. Where each of the player's own shots really ended, as the server said, it shows a small square for 2 seconds: green (`#55ff55`) on a ship's hull or shield, orange (`#ff7d00`) on a rock, cyan (`#55ffff`) on a station, red (`#ff5555`) when it flew its range. The window title adds, beside F8's delay, how many own shots the server fired since F9 and how many ended each way. A Release build has none of it. It is a debugging tool, not a decision, so it has no ADR.

---

## 7. Where the code goes — *proposed, within ADR-004*

| Library | New or changed |
|---|---|
| `NeuronCore` | `DelayedTransport`. |
| `GameCommon` | The protocol (`ShipCommand.sequence`, the sector snapshot and its events); `EntityId`; `CombatTuning.h` beside `FlightTuning.h`; `ShipFlight` gains a way to set its whole state, for reconciliation. |
| `GameLogic` | `FlightServer` grows into the sector's simulation: entities, controllers, command queues, damage, respawn, sensor filtering and snapshots. `LaserShots` sweeps against ships too. New: `OrderPilot`, `CanDamage`, ram resolution, the drones' patrols. |
| `GameApp` | `FlightClient` keeps the unacknowledged commands; new `ShipPrediction` and `SnapshotTimeline`; `FlightScene` draws other ships, damage stages, shields, explosions, debris and arrivals. |
| `InterstellarOutpost` | Wraps the loopback in `DelayedTransport`; the debug key for the delay. |

`NeuronServer` and `NeuronClient` change only if something turns out to be engine-shaped while it is built. Nothing in this slice needs the client and server sides to reference each other.

---

## 8. Done means — *proposed*

On the owner's machine, built through the solution in Debug and Release, run and looked at:

1. Four drones patrol the field. Flying near one makes it turn and attack; flying away, past its leash, makes it return to its patrol.
2. Laser hits on a drone show the hit on its hull, and a drone dies in six hits with an explosion and drifting debris. It comes back ten seconds later by FTL jump.
3. The player's ship shows the light and then the heavy damage stage as its hull falls, explodes at zero, and arrives by FTL jump three seconds later at full strength. Out of fire for three seconds, its shield recharges.
4. With the delay at 0, 50, 100 and 200 ms, the Frigate answers W, S, A, D and Space at once. Drones move smoothly, without stutter or jumps. At 200 ms the drones react visibly late, and nothing else is wrong.
5. Own shots leave the gun the moment Space goes down, at every delay.
6. Ramming a drone head-on at full speed stops both ships, flashes the Frigate's shield and leaves the drone heavily damaged. Nudging against a drone at low speed stops without damage. Under delay, a ram corrects the Frigate back by up to a round trip's flight and nothing else jumps.
7. Tests cover command ordering and the queue limit, sensor range entry and exit with hysteresis, allies' sensors shared, the snapshot's encoding (including malformed input), damage and shield order, `CanDamage` in both zone kinds, ram damage, the minimum closing speed and separation, each order's commands, prediction with zero correction at zero delay, the timeline's interpolation and `DelayedTransport`'s ordering and timing.
8. The checkers pass, and nothing third-party is linked.
