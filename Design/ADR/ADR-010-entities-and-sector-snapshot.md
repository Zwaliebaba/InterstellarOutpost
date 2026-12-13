# ADR-010 — Entities, a command queue and one sector snapshot per player

**Status:** accepted, 2026-12-12. Replaces the two per-tick messages of ADR-007 (`ShipSnapshot` and `ShotSnapshot`) and amends ADR-006's protocol. Step 1 of MVP 2 ([`MVP-Combat.md`](../MVP-Combat.md) §2).

*Renamed 2026-12-13, at the owner's word: what was written here as the **world snapshot**, `WorldSnapshot`, is the **sector snapshot**, `SectorSnapshot`, because it holds what a player senses of their sector, never the whole universe. The file was `ADR-010-entities-and-world-snapshot.md`. Only the name changed; the decision and the wire format did not.*

## Context

MVP 2 puts ships that the server flies, and later other players, in the same sector as the player. The settled design asks for hundreds of players on one server, and for each player to be sent only what their side's sensors reach (`Design.md`, Scale and Sensors). MVP 1's protocol cannot do either. Every pilot was sent their own ship and then every shot in the sector, every tick. Ships had no identity beyond the connection that flew them. The server applied whichever command had arrived last, so it could not say which command a state came from, and the client's prediction (§5, a later step) needs exactly that.

## Decision

- **Every ship is an entity.** It has an `EntityId` (`std::uint32_t`), allocated in order from 1 and never reused while the server runs. It also has a `Faction` (one byte, `PLAYER_FACTION` or `ENEMY_FACTION`) and a `ShipClass` (Frigate or Destroyer), which says what the client draws it with. A connection flies one ship. Ships that orders fly arrive in step 2 (ADR-011), and the server keeps ships and pilots apart already, so they will not need another reshaping.
- **Commands are numbered and queued.** The client numbers each `ShipCommand` from 1, one a tick (`FlightClient` does this, whatever the caller set). The server queues each connection's commands and applies **one a tick, in order**. With the queue empty it repeats the last one. Beyond `COMMAND_QUEUE_LIMIT` (4) waiting, it drops the oldest. A command is now 8 bytes.
- **One `SectorSnapshot` per player**, every `SNAPSHOT_INTERVAL_TICKS`. It carries:
  - **Header:** the tick, the sequence of the last command applied for this player, and the player's own `EntityId`.
  - **Own ship:** its whole `ShipFlightState` (position, velocity, facing, set speed and turn timer), 25 bytes. Position and velocity alone cannot rebuild a ship to predict from.
  - **Sensed ships:** per ship, id, faction, class, hull and shield as whole percentages, position, velocity, facing and whether it is thrusting, 26 bytes each. The player's own ship is one of them.
  - **Events since the last snapshot:** `ShotFired` (tick, shot id, shooter id, the shooter's command sequence, origin, heading; 25 bytes) and `ShotEnded` (tick, shot id, where, and why: a station or expiry; 17 bytes).
- **A shot is sent twice: when it is fired and when it ends.** It flies straight at a fixed speed, so `ShotFired` is enough to draw it all the way. `ShotPositionWorld` (`GameCommon`) is the line the client draws it on, and a test holds it to the server's tick-by-tick steps (`TheClientsLineMatchesTheServersSteps`). MVP 1 sent every shot every tick to every pilot; that grew with the square of the player count.
- **Sensors decide what a player is sent** (`GameLogic/SensorRange`). The observers are the ships of the player's faction, so allies share what they sense. A ship is sent when it is within `SENSOR_RANGE_TILES` (24) of an observer. Once sent, it keeps being sent until it is beyond `SENSOR_RANGE_TILES + SENSOR_HYSTERESIS_TILES` (28) of every observer, so a ship on the edge does not flicker. That state is kept per player. An event is sent when it happened within `SENSOR_RANGE_TILES` of an observer: a shot where it was fired, an end where it ended. The search is a plain loop over every ship and observer; a spatial grid replaces it when a measurement says so.
- **Every event carries its own tick,** which §2's table gave only to `ShotFired`. At a snapshot interval above 1, one snapshot holds events from several ticks, and the client's timeline (§5) has to place each one.
- **Decoding stays strict.** Every count is checked against the bytes left before anything is reserved. An enumeration out of range, a percentage over 100, a direction of none where one is required, or bytes left over all reject the message, which closes the connection.

## Deviations from MVP-Combat.md §2, and why

- **`SNAPSHOT_INTERVAL_TICKS` is 1, not 3, until step 4.** The client still draws its own ship between the last two snapshots, a tick apart. At 3 it would step every third tick until the client predicts its own ship and draws others on a delayed timeline. The interval is a constructor parameter of `FlightServer` (`EventsWaitForTheNextSnapshot` runs at 3), so step 4 changes only the constant.
- **No "damaged light/heavy" flags.** They follow from the hull percentage and the two thresholds, so the client derives them.
- **`ShipClass` is new.** The design drew drones with the Destroyer but gave the snapshot nothing to say which hull a ship is.

## What this forecloses, and what it leaves

- **A shot fired outside sensor range is never drawn,** even if it flies into range: its `ShotFired` was not sent. Its `ShotEnded` may be, and the client ignores an end it has no start for. A shot flies 12 tiles and the range is 24, so this only happens at the edge of what the player can see. If it shows, the fix is to send `ShotFired` for shots whose line crosses the range, not to send every shot.
- **Positions stay `float` on the wire.** Quantizing is a bandwidth measure for a real network, and it would be a new message kind.
- **Events rely on a reliable, ordered channel,** which the loopback is. Over MsQuic they will need a reliable stream or acknowledgements. That is for the network split's ADR to decide.
- **Other ships are sent but not yet drawn.** There are none to draw until the drones arrive in step 2 (ADR-011), which draws them.

## Verification

Measured on Linux with the portable code and a shim of the unit-test framework, built with g++ and clang++: all 122 tests pass. The new tests cover:
- the snapshot's encoding, including exact float bits, record sizes and malformed input;
- the command queue's order, hold and limit;
- shot events once at each end;
- events held for the next snapshot;
- sensor range entry, hysteresis, exit and allies' shared sensors.

clang-tidy 18 is clean on every changed translation unit that builds without the Windows SDK. `FlightScene.cpp` and `Main.cpp` pass a MinGW syntax check against the Windows SDK headers. The Windows build is checked by CI. How it plays was not seen from here: it should fly and fire exactly as before.
