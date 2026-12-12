# MVP 2 — Fight in a shared sky

**Status: draft for the owner's review, 2026-12-12.** Nothing here is built and nothing here is settled except what [`Design.md`](Design.md) already settles. §0 lists what the owner has to answer before code starts.

The second playable build: **the Frigate fights a handful of enemy ships that the server flies, takes damage, is destroyed and comes back.** It is the smallest slice that is both a game and a real test of the architecture the settled Play section asks for: a pilot who also commands, PvE and PvP by zone, a persistent world, and hundreds of players on one server. It builds nothing that the destination would tear out:

- **Every ship is an entity** with an id, and the client receives one world snapshot that the server filters per player, so hundreds of players is a matter of tuning the filter, not changing the protocol.
- **Snapshots go out less often than the tick**, and the client draws other ships smoothed between them, so the client is ready for a network it doesn't have yet.
- **The in-process transport can add delay and jitter**, so the smoothing and the client's prediction of its own ship are tested before the network split, not discovered by it.
- **Enemy ships are flown by orders** — move to, attack, follow — that become ship commands, the same commands a player sends. Fleet command later is "let the player give those orders", not a second game.

The markers are those of [`MVP-Flight.md`](MVP-Flight.md): **settled** parts carry the owner's date, **proposed** parts are Claude's engineering design and become an ADR in the commit that builds them (AGENTS.md §6). Everything in `MVP-Flight.md` that this file does not replace still holds: the throttle-and-turn flight, the laser, the station field, blocking, draw order, the camera and the view.

---

## 0. Owner's questions — *open, needed before code*

1. **What does the enemy look like?** The six `Alien-Test*` sheets have no directions, no `Idle`/`Engine` tags and no `Pivot`/`Gun` slices, and "Do aliens rotate?" is still open in `Design.md`. Three ways forward:
   - **(a)** a stand-in hull for this slice: the **Destroyer**, which has 8 directions with all tags and slices, drawn with the nearer of its 8 facings as the laser is (ADR-007). It reads as a different ship without faction recolouring. *Claude's recommendation: the engineering is the same as the Frigate's, and the art question stays open rather than being answered by accident.*
   - **(b)** one alien sheet as a creature that doesn't turn (`Alien-Test2` has a `Loop` tag). That answers "Do aliens rotate?" with *no*, and needs a `Pivot` slice and a size.
   - **(c)** the owner draws a directional alien first, and this slice waits for it.
2. **Shields in this slice?** Ships have shields (`Design.md`), and `Effect-Shield-Small|Medium|Large` each have a `Hit` tag. Proposed **in** (§3): the art exists, and a shield changes how a fight plays, so tuning damage without one would be tuned twice.
3. **PvP in this slice?** Proposed: the whole field is a **PvE zone**. The zone rule is built and unit-tested with a PvP zone, but a second human is needed to play PvP, and the in-process build has one window.
4. **Any hull or shield readout?** Proposed **none**: the two damage overlays and the shield bubble are the feedback, and a HUD needs UI art that is not drawn yet. The risk is a player who can't tell 40 % from 60 %.
5. **Ship against ship.** Proposed: ships **pass through each other**, as shots already pass through ships today. Ramming would need a collision response the flight model doesn't have.

---

## 1. Scope — *proposed*

| | |
|---|---|
| Player | The Frigate as in MVP 1, now with **hull and shield**. Destroyed at zero hull; back after `RESPAWN_TICKS` at the start point, arriving by FTL jump. |
| Enemies | **Four drones**, flown by the server (§4), on patrol routes through the field. They attack a player who comes within range and give up when the player is out of reach or destroyed. Destroyed drones return after `DRONE_RESPAWN_TICKS`. |
| Weapon | **The laser** from MVP 1, unchanged in feel, now **stopping on ships and doing damage** (§3). |
| Damage shown | **Two damage stages** (`Effect-Damage`, `Light_Loop` and `Heavy_Loop`) at the hull's `Pivot_D<n>`; **shield hit** (`Effect-Shield-Small`, `Hit`); **destruction** (`Effect-Explosion-Small`, `Explode`, then `Effect-Debris`, one of `Drift_A|B|C`); **arrival** (`Effect-FTL-Small`, `JumpIn`). The Frigate counts as small; relative sizes are still open in `Design.md`, so this is the slice's assumption, not a decision. |
| Zone | One zone, **PvE**, covering the field. |
| Network | Still in process (ADR-006), with **injectable delay and jitter** on the transport (§6). |

**Out:** persistence, accounts, the network split over MsQuic, fleet command for the player, faction recolouring, the other weapons, HUD and UI, audio, sectors and anything beyond the 48 × 48 field, a second human client.

---

## 2. Entities and the world snapshot — *proposed; becomes ADR-009*

**Entities.** Every ship on the server is an entity with an `EntityId` (`std::uint32_t`), allocated in order and never reused while the server runs. A ship has a **controller**: a connection (a player) or a set of orders (§4). A ship belongs to a **faction**, a small integer; this slice has two, the players' and the enemy's. The eight faction colours and their ramps stay open in `Design.md`; nothing here draws by faction yet.

**Commands.** `ShipCommand` gains a `sequence` (`std::uint32_t`), counted up by the client once a tick. The server queues each connection's commands and applies **one per tick, in order**. If the queue is empty it repeats the last command; if more than `COMMAND_QUEUE_LIMIT` are waiting, it drops the oldest. Each player's snapshot says which sequence was the last applied, which is what the client's prediction needs (§5).

**The world snapshot** replaces `ShipSnapshot` and `ShotSnapshot` with one message kind, sent to each player every `SNAPSHOT_INTERVAL_TICKS`:

| Part | Contents |
|---|---|
| Header | Server tick; the last command sequence applied for this player; the player's own `EntityId`. |
| Own ship | Its **whole** flight state: position, set speed, facing, and the turn timer. The client can't rebuild a ship it predicts from position and velocity alone. |
| Ships in range | Per ship: id, faction, hull and shield as whole percentages, position, velocity, facing, and flags (thrusting, damaged light/heavy). About 25 bytes each. |
| Events since the last snapshot | `ShotFired` (shot id, shooter id, the shooter's command sequence, tick, origin, heading), `ShotEnded` (shot id, where, and why: station, ship, shield, expiry), `ShipDestroyed` (id, where), `ShipArrived` (id, where). |

**Shots are sent once, not every tick.** A shot flies straight at a fixed speed, so its spawn event lets the client draw it all the way to its `ShotEnded`. MVP 1 sent every shot to every pilot every tick; that was fine for one pilot and would not survive hundreds.

**Interest.** Each player receives the ships within `INTEREST_RADIUS_TILES` of their own ship, and the events that happened within it. A ship that has entered stays until it is beyond `INTEREST_RADIUS_TILES + INTEREST_HYSTERESIS_TILES`, so a ship on the edge doesn't flicker. On a 48 × 48 field the radius covers nearly everything. That is deliberate: the filter is in place and tested, and the field is what grows later. The search is a plain loop over ships. A spatial grid replaces it when a measurement says it has to, not before.

| Constant | Start | Intent |
|---|---|---|
| `SNAPSHOT_INTERVAL_TICKS` | 3 | 20 snapshots a second, against a 60 Hz tick |
| `COMMAND_QUEUE_LIMIT` | 4 | About 65 ms of commands before the oldest are dropped |
| `INTEREST_RADIUS_TILES` | 24 | A 640 × 360 view reaches about 14 tiles from the ship sideways and 16 up and down; 24 adds a margin for ships about to come into view |
| `INTEREST_HYSTERESIS_TILES` | 4 | Keeps a ship on the edge from flickering in and out |

**What it forecloses.** Positions stay `float` on the wire for now. Quantizing them is a bandwidth measure for when the snapshot is measured over a real network; a quantized snapshot would be a new message kind. Events are delivered reliably because the loopback is reliable. Over MsQuic they will need a reliable stream or acknowledgements, and that is the network split's ADR to decide, not this one.

---

## 3. Damage — *proposed; figures to be tuned by feel*

**Hits.** A shot ends at the first thing its sweep enters: a station footprint as today, or the collision square of a ship **other than its shooter's**, which can be damaged by it under the zone rule. In a PvE zone a shot passes through ships of its shooter's faction, exactly as it does today. In a PvP zone it stops on any ship but its shooter's. The rule is one function, `CanDamage(attacker, target, zone)`, in `GameLogic`.

**Shield, then hull.** A hit takes `LASER_DAMAGE` from the shield first. What the shield can't absorb comes off the hull. A shield hit plays `Effect-Shield-Small` round the ship; a hull hit plays the laser's `Hit`. The shield recharges at `SHIELD_RECHARGE_PER_SECOND` once `SHIELD_RECHARGE_DELAY_TICKS` have passed without a hit.

**Stages.** At or below `DAMAGE_LIGHT_PERCENT` hull the ship carries `Light_Loop` at its `Pivot_D<n>`; at or below `DAMAGE_HEAVY_PERCENT`, `Heavy_Loop`. At zero hull it is destroyed: it leaves the world, `Explode` plays where it was, and a debris drift follows.

**Respawn.** A destroyed player's ship comes back after `RESPAWN_TICKS` at `SHIP_START_WORLD`, at full hull and shield, with the FTL arrival effect. Nothing is lost: what death costs is a question for the persistent world, not for this slice.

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

---

## 4. Orders and the drones — *proposed; becomes ADR-010*

**An order becomes a command.** A ship flown by orders gets a `ShipCommand` every tick from an `OrderPilot` that reads its current order and the world as the server sees it. Players and drones are then flown by the same flight model, under the same limits, through the same code: a drone can't turn faster or brake harder than a player, because it can't send anything a player can't. The orders in this slice:

| Order | The pilot's commands |
|---|---|
| `MoveTo(point)` | Turn toward the point by the shorter way, raise the speed, and lower it to arrive with zero speed. Done within `ARRIVE_TILES`. |
| `Patrol(points)` | `MoveTo` each point in turn, round and round. |
| `Attack(entity)` | Turn toward the target. Fire when it lies within half a facing step (±11.25°) of the nose and within the laser's range. Close to `ATTACK_RANGE_TILES` and hold there. |
| `Follow(entity)` | `MoveTo` a point `FOLLOW_TILES` behind the leader, again each tick. Not used by the drones; it is here because escorts are the next thing orders are for. |

**Drones.** Each drone patrols a fixed loop of points between the stations. It switches to `Attack` on a player within `DRONE_AGGRO_TILES`, and back to its patrol when the player is beyond `DRONE_LEASH_TILES` or destroyed. A drone's gun cools at `DRONE_LASER_COOLDOWN_TICKS`, half the player's rate, so four of them are a fight and not an execution.

**Steering through stations.** `MoveTo` heads straight for its point and slides along whatever blocks it, as the player's ship does. The patrol points are placed so a straight line between them is clear. Path-finding round stations is a decision for when orders come from a player, who will point anywhere.

| Constant | Start | Intent |
|---|---|---|
| `ARRIVE_TILES` | 0.5 | |
| `ATTACK_RANGE_TILES` | 8 | Inside the laser's 12 tiles, so most shots that leave the gun can land |
| `FOLLOW_TILES` | 2 | |
| `DRONE_AGGRO_TILES` | 10 | About half a screen |
| `DRONE_LEASH_TILES` | 16 | |
| `DRONE_LASER_COOLDOWN_TICKS` | 24 | 2.5 shots a second |

---

## 5. The client: prediction and smoothing — *proposed; becomes ADR-011*

The client today draws the server's word, a tick late, with no delay in between. With a delay it would answer W a round trip after the key went down. So the client splits into two timelines.

**The own ship is predicted, in the present.** The client keeps every command it has sent and not yet seen applied. When a snapshot arrives, it sets its copy of the ship to the server's state and replays the unacknowledged commands through the same `ShipFlight::Step` the server runs (`GameCommon`). Any difference between the two is the server correcting the client. A difference under `PREDICTION_SNAP_TILES` is blended away over `PREDICTION_BLEND_MS`; a larger one snaps. With the same code in the same executable and no delay, the difference is zero, and a test says so. Under jitter the server sometimes repeats a command because the next one hasn't arrived, and that is the correction the blend exists for.

**Everything else is drawn in the past.** Other ships, their shots and every effect are drawn at `INTERPOLATION_DELAY_MS` behind the latest snapshot, between the two snapshots on either side of that time. Position is interpolated linearly. The facing is the earlier snapshot's, so the hull never shows a facing the server never had. Shots from `ShotFired` events are drawn along their line on the same delayed clock and end at their `ShotEnded`, which has always arrived by then.

**Own shots are predicted too.** A shot that leaves the gun a round trip after Space feels broken, and whether a shot leaves is decided by the cooldown and the command stream, both of which the client has. So the client fires a predicted shot from its predicted muzzle and swaps it for the server's when the `ShotFired` with its own command sequence arrives. A predicted shot stops on stations by itself, since they don't move. It also stops, for the eye only, on a ship drawn in its path. The server alone decides damage. *This is the piece most worth cutting if the slice runs long.* Without it the laser fires late under delay and nothing else changes.

**The muzzle flash and engine** follow the predicted ship, as today.

| Constant | Start | Intent |
|---|---|---|
| `INTERPOLATION_DELAY_MS` | 100 | Two snapshot intervals: one late or lost snapshot doesn't stall another ship |
| `PREDICTION_SNAP_TILES` | 1.0 | |
| `PREDICTION_BLEND_MS` | 100 | |

---

## 6. Delay on the in-process transport — *proposed*

A `DelayedTransport` in `NeuronCore` wraps any `Transport` and holds each message until a release time: the send time plus a delay, plus a jitter drawn from a seeded PRNG that never reorders messages. It takes its clock as a parameter, so tests step time by hand. The executable wraps both ends of the loopback in it.

**A debug key cycles the one-way delay** through 0, 50, 100 and 200 ms, with jitter of a fifth of the delay. The current setting shows in the window title. Packet loss is not simulated: the loopback is reliable and ordered, and losing messages from a reliable channel would test something that will never happen. Unreliable delivery is the network split's to design and test.

---

## 7. Where the code goes — *proposed, within ADR-004*

| Library | New or changed |
|---|---|
| `NeuronCore` | `DelayedTransport`. |
| `GameCommon` | The protocol (`ShipCommand.sequence`, the world snapshot and its events); `EntityId`; `CombatTuning.h` beside `FlightTuning.h`; `ShipFlight` gains a way to set its whole state, for reconciliation. |
| `GameLogic` | `FlightServer` grows into the world: entities, controllers, command queues, damage, respawn, interest and snapshots. `LaserShots` sweeps against ships too. New: `OrderPilot`, `CanDamage`, the drones' patrols. |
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
6. Tests cover command ordering and the queue limit, interest entry and exit with hysteresis, the snapshot's encoding (including malformed input), damage and shield order, `CanDamage` in both zone kinds, each order's commands, prediction with zero correction at zero delay, the timeline's interpolation and `DelayedTransport`'s ordering and timing.
7. The checkers pass, and nothing third-party is linked.
