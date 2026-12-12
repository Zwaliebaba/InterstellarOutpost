# ADR-011 — Orders, and drones flown by them

**Status:** accepted, 2026-12-12. Step 2 of MVP 2 ([`MVP-Combat.md`](../MVP-Combat.md) §4). Builds on ADR-010's entities and command queue.

## Context

MVP 2 needs an enemy: four drones the server flies, which patrol, attack a player who comes near, and give up on one who gets away. Later, players will give orders to ships of their own (escorts first). The question is how a ship that no connection flies is moved, without a second flight model that can turn faster, brake harder or aim better than a player can.

This step comes before damage, which the plan had first. Damage needs something to shoot at, test against and see, and the drones are that.

## Decision

- **An order becomes a command.** `OrderPilot` (`GameLogic`) holds one `Order`, a `std::variant` of `MoveToOrder`, `PatrolOrder`, `AttackOrder` and `FollowOrder`. Each tick it reads the ship's `ShipFlightState` and, through a `ShipLookup`, where other ships are and which way they face. It answers with the same `ShipCommand` a player's client sends. The server flies drones and players through one function, `FlightServer::Fly`: the same flight model, the same station blocking, the same gun. A drone differs only in its gun's interval, `DRONE_LASER_COOLDOWN_TICKS` (24) against the player's 12, which is a property of the ship (`laserIntervalTicks`), not of the pilot.
- **Steering.** The ship turns the shorter way to the nearest of the 16 facings toward its point. Farther than `STEER_SLACK_MIN_TILES` (4), it doesn't turn while the bearing is within half a facing step plus `STEER_SLACK_DEGREES` (4°), so a bearing lying between two facings doesn't make it flick between them every turn step. It lowers the speed when it is more than a step plus the slack off its bearing, and when the distance left is within its stopping distance plus one tick's travel. Otherwise it raises the speed. It doesn't path-find: it heads straight for its point and slides along what blocks it, so a drone's patrol points are placed with a clear line between them.
- **The orders:**
  - `MoveTo` is done within `ARRIVE_TILES` (0.5) and then brakes to a stop.
  - `Patrol` is `MoveTo` to each point in turn, round and round, and is never done.
  - `Attack` closes to `ATTACK_RANGE_TILES` (8) and holds there. Its aim has no slack. It fires when the target lies within half a facing step (11.25°) of the nose and inside the laser's 12 tiles. It is done when the target has left the sector.
  - `Follow` keeps `FOLLOW_TILES` (2) behind the leader, facing the way the leader faces. No drone uses it yet.
- **Drones.** `FlightServer::AddDrone(route)` adds an `ENEMY_FACTION` Destroyer at the route's first point, facing its second, on `Patrol`. Each tick, before the pilot is asked for a command:
  - **Aggro.** A patrolling drone attacks the nearest ship of another faction within `DRONE_AGGRO_TILES` (10) of itself.
  - **Leash.** An attacking drone gives up when its target is more than `DRONE_LEASH_TILES` (16) from the **patrol route**: the nearest point on any leg of its closed loop. It also gives up when its target has gone. It then resumes its patrol at the point nearest where it is.
  - It does not aggro on a ship already past the leash, which would only turn it straight back.
- **The routes.** `DroneRoutes.h` holds four square loops, one in each corner of the field. Sampled every 1 % of each leg, every leg keeps at least 3 tiles from every station footprint (3.6, 3.0, 5.0 and 3.0 for the four routes, measured against the placements after City, Biosphere and Depot grew to 2×2 decks). Every point is more than 12 tiles from `SHIP_START_WORLD`, so a player who has just entered is not attacked at once. A test flies each route for two minutes against the real stations and fails if the ship's square comes within a tile of one.
- **Order of a tick.** Shots in flight move, then each player's queued command is applied, then each drone's order is chosen and its command computed, all from where the ships stood before any drone flew; then the drones fly. A drone therefore reacts to a player one tick late, as a player's client reacts to a drone at best one tick late.
- **The client** draws every other ship it is sent with the sprite its `ShipClass` names (the Destroyer for drones), with its own `ShipEngineAnimation`, interpolated between the last two snapshots as the own ship is, and with a muzzle flash when it fires. Each ship's draw id is `0x20000000 | id`, stable from frame to frame.

## Deviation from MVP-Combat.md §4, and why

- **The leash is measured from the patrol route, not from the drone.** §4 says a drone returns to its patrol "when the player is beyond `DRONE_LEASH_TILES`". Measured from the drone, that never happens to a player who flies away: the drone has the player's top speed and holds `ATTACK_RANGE_TILES` behind them, so it would follow them across the universe. That contradicts §8's first acceptance test ("flying away, past its leash, makes it return to its patrol"). `ADroneGivesUpOnAPlayerPastItsLeash` fails with the leash measured from the drone and passes measured from the route.

## What this forecloses

- A drone cannot do anything a player cannot. A harder enemy is a ship with different numbers (gun interval now; hull and shield in step 3), never a pilot with privileges. A future server-side "cheat" for difficulty would have to be a decision that overturns this one.
- Orders do not path-find. A player's order to a point behind a station slides along it and can stall there. Path-finding is the decision to take when players give orders, not before.
- Orders read the sector as the server sees it, through `ShipLookup`, not as the drone's side senses it. A drone can attack a player its own faction cannot see. In this slice aggro range (10) is well inside sensor range (24), so the difference does not show; it will matter once enemies have sensors worth hiding from.
