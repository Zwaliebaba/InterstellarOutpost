# ADR-007 — The laser is simulated by the server, and the command becomes controls

**Status:** accepted, 2026-12-12. Amends the protocol in ADR-006. Its two per-tick messages, `ShipSnapshot` and `ShotSnapshot`, are replaced by ADR-010's sector snapshot; the rest stands.

## Context

The owner changed the controls on 2026-12-12. W and S now raise and lower a set speed that the ship holds with no key down, A and D turn the nose, and Space fires (Design.md, MVP controls). The weapon is the laser. Its shots fly from the gun, stop on a station with the `Hit` effect, and do no damage. ADR-006's command was one direction or none, which these controls cannot express. And a shot is game state: the server owns every ship, so it has to own the shots too.

## Decision

- **A `ShipCommand` is the controls, not a direction:** throttle (hold, raise or lower), turn (none, left or right), and whether the trigger is held. That is 4 bytes. It is still a set of small enumerations, 18 values in all, so a client still cannot hand the server a number. A byte out of range is malformed, and it closes the connection as before.
- **The server decides when a shot leaves.** A held trigger fires at once, then every `LASER_COOLDOWN_TICKS` (12 ticks, five shots a second). The cooldown is the server's, per pilot. A client that sends `fire` every tick gets no more shots than one that holds Space.
- **`Game::LaserShots` (`GameLogic`) owns every shot.** A shot starts `LASER_MUZZLE_TILES` (1.0) ahead of the ship's centre and flies straight at 16 tiles a second. Each tick it moves as a segment, tested against every station footprint with a slab test. If the segment enters a footprint, the shot ends there and becomes a hit, reported `LASER_HIT_STANDOFF_TILES` short of the face. That keeps the hit effect's own small footprint outside the station's, so the draw order is never ambiguous. A shot that flies 45 ticks (a range of 12 tiles) ends without a hit. (It also ended on leaving the field until the owner removed the field's wall; see ADR-009's amendment.) A station nearer than the muzzle is hit at once. Shots pass through ships, since nothing takes damage yet.
- **Shots already in flight move before the ships do,** and new shots are fired after. A shot is first seen at the muzzle, never one step past it.
- **Two messages a tick, in order.** First each pilot's `ShipSnapshot`, which gains a `fired` flag so the client can play `Muzzle` at the ship's `Gun_D<n>` slice: 24 bytes. Then one `ShotSnapshot`, the same for every pilot. It carries the tick, a count and the shots (id, position, heading: 13 bytes each), then a count and the hits (position: 8 bytes each). A count is checked against the bytes actually left before anything is reserved for it (`ByteReader::RemainingBytes`). A forged count is rejected, not allocated.
- **Shot ids are never reused,** so the client follows a shot from tick to tick and interpolates it like the ship. A hit is an event, reported once in the tick it happens. The client plays `Hit` once and forgets it.
- **The client dispatches on the kind byte** (`KindOf`). A kind a server never sends, a command included, closes the connection.

The 1.0-tile muzzle offset was measured against the art, on the 16-facing Frigate (`f81d09e`). For each facing, `Gun_D<n>` minus `Pivot_D<n>` in the baked sidecar was compared with where one tile along that heading projects. The two differ by 1.0 px at best (SW, NW) and 4.6 px at worst (W, E), so a shot leaves within 5 px of the drawn flash on every heading.

- **Shots fly on all 16 headings, but the laser art has 8** (`Fly_D1`..`Fly_D8`, in the old 8-direction numbering, where n is the heading D(2n − 1)). The owner chose this over snapping shots to the compass points. A shot on an in-between heading is drawn with whichever neighbouring Fly sprite is nearer in angle once both are projected to the screen (`Game::LaserFlyNumber`). The projection squashes the world vertically, so the two neighbours are never equally near. The bolt is a few pixels long, so the 22.5° skew is slight. Drawing 16-direction Fly art later changes only that function.

## What this forecloses

- **Hit-scan or client-decided hits.** A client draws shots; it never decides that one hit.
- **A shot that inherits the ship's velocity.** Shots fly at a fixed speed along one of the 16 headings.

## Left open

- **Interest management.** Every pilot receives every shot in the field. With 48 × 48 tiles and five shots a second per pilot that is small, but it is the first message that grows with the number of players.
- **Damage, shields and ship hits,** when ships can be hurt. Then a shot tests ships as well as stations, and the owner's own ship is excluded.
- **Prediction of one's own shots.** Across a network a shot appears a round trip after Space is pressed. The muzzle flash could play at once, client-side, when prediction arrives.
