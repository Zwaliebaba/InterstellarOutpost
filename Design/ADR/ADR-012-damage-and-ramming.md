# ADR-012 — Damage, ramming, destruction and return

**Status:** accepted, 2026-12-12. Step 3 of MVP 2 ([`MVP-Combat.md`](../MVP-Combat.md) §3). Builds on ADR-010's entities and snapshot and ADR-011's drones. Adds to ADR-010's snapshot; nothing in it is removed.

## Context

Since step 2, shots fly through ships and ships fly through each other. MVP-Combat §3 sets out what should happen instead: shields and hulls, the zone rule, rams, destruction and return. Its figures are starting points, to be tuned by feel. This ADR records how that is built, and the places where the text had to be made precise or had a gap.

## Decision

- **The zone rule is one function,** `CanDamage(attacker, target, zone)` in `GameLogic/Combat`. A ship's `Combatant` is its faction and the `PlayerId` that controls it (`NO_PLAYER` for a drone).
  - **PvE:** a ship can damage the ships of other factions.
  - **PvP:** a ship can damage any ship except those of the same player.
  - **Two ships nobody controls** fall back to the PvE rule, so in PvP drones of one side do not fight each other. §3 does not cover this case; it is the narrowest reading that keeps enemies from shooting their own.
  - **The sector is PvE.** `FlightServer` takes the zone as a constructor parameter, and the ram tests run in PvP, where two players can collide.
- **Shots strike ships.** `LaserShots` sweeps each shot against the stations and against the square of every ship the zone rule lets its shooter damage, and it stops at whichever it enters first. On a tie the station is struck. A shot never strikes its own shooter. It keeps its shooter's `Combatant`, so it still obeys the rule after the shooter is destroyed. Ships are swept where they stand at the start of the tick's flying, which is also where a gun that fires this tick sees them.
- **Shield, then hull** (`Durability`). A blow comes off the shield first, and what the shield can't take comes off the hull. The result is `Shield` if the shield took it all, `Hull` if any reached the hull. Every blow restarts the 3 s recharge delay. Hull never recharges. Percentages are rounded down, but a ship with any hull left reads at least 1 %, so a living ship never looks dead.
- **Damage stages are derived, not sent.** The client reads light and heavy damage from `hullPercent` against `DAMAGE_LIGHT_PERCENT` and `DAMAGE_HEAVY_PERCENT`. §2's table had separate flags for them, which would only repeat what the percentage already says.
- **The snapshot gains:**
  - `ShotEnded` gains a `targetId` and the reasons `Shield` and `Hull`. It is 21 bytes.
  - `ShipsCollided`: both ids, where they met, and what the ram did to each (`HitKind`: `None`, `Shield` or `Hull`). It is 22 bytes. §2 did not list it, but the client needs it to flash a shield on a ram.
  - `ShipDestroyed`: id, position and the velocity the debris carries on with. It is 24 bytes.
  - `ShipArrived`: id and position. It is 16 bytes.
  - Every event is sensed where it happened.
- **Rams.**
  - **When:** after every ship has flown, any two whose squares overlap and that can damage each other have collided.
  - **Damage:** the closing speed is the part of their relative velocity, as actually flown that tick, that lies along the line between their centers. Each ship takes `RAM_DAMAGE_PER_TILE_PER_SECOND` × closing speed, shield first, or nothing below `RAM_MIN_CLOSING_TILES_PER_SECOND`.
  - **Effect:** both ships stop dead (`ShipFlight::Stop`). Each is pushed half the overlap, plus 0.001 tile, along the axis of least overlap (`ShipFlight::Displace`), and a station can cut that push short.
  - **Refinement over §3: two ships that overlap while already moving apart are only pushed apart, not stopped, and that is not a collision.** A station can block a push and leave the pair overlapping. If they were stopped as well, they would be stopped every tick until the overlap had gone. The ship trying to leave would be held, with its set speed reset every tick, and could never get away. Two ships that overlap where they arrive, closing at 0, are likewise only separated.
  - Ships that can't damage each other pass through each other.
- **Destruction and return.** At the end of the tick's shots, and again at the end of the tick, every ship with no hull left is destroyed. It leaves the sector, and a `ShipDestroyed` is sent. A ship that comes back is a **new entity with a new id**, as ADR-010 requires: ids are never reused, and whatever was attacking the old one has lost it. The return is announced with `ShipArrived`.
  - **A player's ship** comes back after `RESPAWN_TICKS` (3 s) as a Frigate at `SHIP_START_WORLD`, facing `SHIP_START_FACING`, at full hull and shield. Until then `ownShipId` is 0, and `ownShip.positionWorld` is where the ship was lost. The player's sensors also watch from there, so they see their own ship go and what happens after. The client holds its view there and draws no own ship. A player who has just joined arrives with `ShipArrived` too. Commands sent while there is no ship are used up and ignored, so the queue doesn't back up.
  - **A drone** comes back after `DRONE_RESPAWN_TICKS` (10 s) at the first point of its patrol, on patrol.
- **Order of a tick:**
  1. Commands are read, and ships whose time has come return.
  2. Shots in flight move and strike, and the destroyed are removed.
  3. Each player's command is applied.
  4. Each drone's order is chosen and its command computed, and the drones fly.
  5. Rams are resolved and shields recharge.
  6. The destroyed are removed, and events are sorted out by who senses them.
  7. On a snapshot tick, snapshots are sent.
- **The client, until step 5's effects,** plays the laser's `Hit` wherever a shot ended on a station or a ship.

## What this forecloses

- A ship's identity does not survive its destruction. Anything that must follow a player across deaths (a score, a target lock, a fleet) keys on `PlayerId`, not `EntityId`.
- Rams are resolved pairwise, in entity order, after all ships have flown. In a pile-up of three or more, a ship separated from one may be pushed into another, and the overlap is resolved on the next tick. That is acceptable for a last resort that drones never seek. A pile-up that has to resolve in one tick would need an iterative solver, and that would be a new decision.
- Positions, hull and shield are `float`, and none of this is a deterministic core (AGENTS.md R16). The client predicts only its own flight (ADR-013), never damage.
