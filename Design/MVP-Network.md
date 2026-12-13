# MVP 3 — One sector, many pilots, over QUIC

**Status: drafted 2026-12-13 from the owner's answers (§0). All five steps are built: the measurement run ([ADR-016](ADR/ADR-016-measurement-run.md)), MsQuic on localhost ([ADR-019](ADR/ADR-019-quic-on-localhost.md)), the scale fixes ([ADR-020](ADR/ADR-020-sensor-and-ram-grid.md)), the safe zone ([ADR-017](ADR/ADR-017-safe-zone.md)) and faction colours ([ADR-018](ADR/ADR-018-faction-colors.md)). The build was planned in five steps (§8), each merged on its own. The HUD, added at the owner's request on 2026-12-13, is built too ([`HUD.md`](HUD.md), [ADR-021](ADR/ADR-021-hud-and-directwrite-text.md)).**

The third playable build. MVP 2 made the sector a shared sky, but it was tested only with one pilot over an in-memory link. This slice puts load and a real network stack under that sky. **The server still runs inside the executable and the owner plays with one client.** But the client reaches the server through **MsQuic on localhost**, and a separate headless run fills the sector with **simulated players**, so what one server can carry is **measured** rather than assumed. The play build gains the two settled rules that a crowd needs: **a safe zone round the Starbase with open PvP everywhere else**, and **factions drawn in their own colours**.

Nothing here is torn out by the step after it, which is moving the server into its own process:

- **The game code still talks through `Transport`.** Today a QUIC transport on localhost replaces the loopback. When the server leaves the process, only the address it listens on changes.
- **The measurement is a mode of the executable**, so it runs the same code the player does: the same `FlightServer` and the same encoding, over either transport.
- **The zone rule and the faction colours are the destination's**, not stand-ins.

The markers are those of [`MVP-Flight.md`](MVP-Flight.md): **settled** parts carry the owner's date. **Proposed** parts are Claude's engineering design, and each becomes an ADR in the commit that builds it (AGENTS.md §6). Everything in [`MVP-Combat.md`](MVP-Combat.md) that this file does not replace still holds.

---

## 0. Owner's decisions — *settled 2026-12-13*

1. **MVP 3 is multiplayer, with the server still inside the executable and tested with one human client.** The split into its own process and a second human client come later.
2. **Simulated sessions stand in for many players.** The server holds N player connections that no human drives; their snapshots are built and encoded exactly as a real player's are.
3. **They appear in a measurement run only**, a headless mode of the executable. The game the owner plays has the Frigate and the four drones, as in MVP 2.
4. **MsQuic is in scope, over localhost**, in the play build as well as the measurement run.
5. **How processes map to sectors is decided later.** This slice runs one sector in one process and builds nothing that rules out either answer.
6. **The load target is measured, then decided.** No pass mark is set in advance. §7 says what is measured and the owner sets the target from the figures.
7. **Sensor range, the safe zone and factions** are carried into the play build.
8. **The safe zone starts at 12 tiles** from the Starbase's deck and is tuned by feel. That settles `Design.md`'s open question for now.
9. **The player is Navy and the drones are Red**, from the eight approved Apollo ramps.

---

## 1. Scope — *proposed*

| | |
|---|---|
| Player | The Frigate as in MVP 2, drawn in **Navy**. It arrives, and comes back after destruction, **inside the safe zone** (§4). |
| Enemies | The four drones, drawn in **Red**, on patrol routes **outside the safe zone** (§4). |
| Zones | One **safe zone** round the Starbase, where nobody can be damaged. The rest of the sector is **PvP**. |
| Transport | **MsQuic on localhost** between the client and the in-process server. F8's debug delay still applies, on top of it. The loopback stays for tests. |
| Measurement | `InterstellarOutpost.exe --measure` runs headless with N simulated sessions, over the loopback or QUIC, and writes the figures in §7. |
| Scale | Whatever the measurement shows the server cannot afford is fixed, in a step of its own (§6). |

**Out:**

- the server in its own process, and a second human client;
- persistence and accounts;
- datagrams and loss handling;
- delta-compressed snapshots, unless §6's measurement asks for them;
- a drawn boundary of the safe zone in the world (see §4);
- fleet command;
- HUD and UI; *the owner brought the HUD in on 2026-12-13: [`HUD.md`](HUD.md), step 6;*
- sectors and FTL travel between them;
- alliances beyond "same faction".

---

## 2. Simulated sessions and the measurement run — *built; [ADR-016](ADR/ADR-016-measurement-run.md)*

**A simulated session is a client with no window.** It connects through the same `Transport` a player's client uses. It sends one `ShipCommand` a tick, with the sequence counted up, and receives and **decodes** every snapshot, so a malformed one fails the run. The decode is client cost, not server cost: the session times it separately and does not add it to the server's figure.

Each session flies with a `SimulatedPilot` (`GameApp`), driven by a seeded PRNG. It holds a throttle for a random 1–4 s and turns toward a random point inside its area. It fires whenever another ship lies within half a facing step of its nose. That gives the server the load a real fight gives it: shots, hits, rams, destruction and respawn. The sessions have no prediction and do no drawing.

**Two layouts are measured.** Each fixes where the sessions arrive and the area they stay in. Both lie west of the station field and clear of the safe zone §4 adds, and a session arrives at a point drawn from a fixed seed inside its layout's area:

| Layout | Area | What it stands for |
|---|---|---|
| **Clustered** | A 32 × 32 tile square centred at world (-30, 24), west of the station field | **One fight with everyone in it.** Every session senses every other, which is the worst case for the snapshot and for sensors. |
| **Spread** | A 256 × 256 tile square centred at (-160, 24), also west of the field: at N = 250, about 7 sessions to a sensor circle | **A busy sector.** Pilots are spread out, fights are local, and the sessions belong to **eight factions**, dealt round-robin: the player's faction (0) and the values 2 to 8, never the drones' (1). Allies share their sensors (ADR-010), so a session still senses everything within range of any ship of its faction, wherever in the sector that ship is. ADR-016 records what that means for the figures. |

The sessions arrive outside the safe zone, so PvP applies and sessions of any faction fight each other and the drones. **Clustered** puts every session in the player's faction (Navy): one side and one fight, where every session is an observer for every other. **Spread** deals them to eight factions, because the design has eight faction colours and an ally is a ship of the same faction in this slice. With every session in one faction, the shared sensors made every session sense every other at any distance, so a "spread" layout had no locality (ADR-016).

**The measurement run** is `InterstellarOutpost.exe --measure <sessions> <clustered|spread> <loopback|quic> <seconds>`. It opens no window and creates no graphics device. It runs the server's tick as fast as it will go, ignoring the wall clock, for 600 ticks of warm-up and then the given number of seconds' worth of ticks. Over QUIC it keeps to 60 ticks a second of wall time instead, because QUIC delivers in real time and an unpaced loop would leave the sessions flying by snapshots seconds old (ADR-019); each session then has its own QUIC connection on 127.0.0.1, pinned as the play build's is. It then writes one line of figures to standard output and to `measure.csv` beside the executable. Unbounded ticking measures what a tick costs, not whether the server keeps up at 60 Hz. The second question is a division, and §7's table does it.

| Figure | How |
|---|---|
| Server tick, median and 99th percentile, µs | `std::chrono::steady_clock` (the performance counter under MSVC) round each `FlightServer::Tick()` |
| Snapshot bytes per session per second | Bytes passed to `Transport::Send` by the server, divided by sessions and simulated seconds |
| Ships sensed per snapshot, mean | Counted in the decoded snapshots |
| Client decode per snapshot, median µs | Timed in the sessions, reported apart from the server |
| QUIC only: server process CPU, % of one core | `GetProcessTimes` over the measured ticks, minus the wall time of the sessions' ticks on the game thread, per simulated second. MsQuic works on its own threads, which the tick timer does not see; their time, both ends' stack, is counted as the server's, so the figure is an upper bound (ADR-019) |

---

## 3. MsQuic on localhost — *built; [ADR-019](ADR/ADR-019-quic-on-localhost.md)*

**Both ends live in this process and talk over the loopback interface.**

- **Server side (`NeuronServer`).** A `QuicListener` binds `127.0.0.1` on a port the OS chooses. Binding to loopback means no other machine can connect and Windows Firewall raises no prompt. The listener hands each accepted connection to the game as a `Transport`.
- **Client side (`NeuronClient`).** A `QuicClientTransport` connects to that port.
- **Who calls MsQuic.** ADR-005 already names `NeuronClient` and `NeuronServer` as the two libraries that reference MsQuic, and keeps the shared libraries free of it. The length-prefixed framing is plain bytes, so `NeuronCore` has a `MessageFramer` that both sides use and that is tested without a socket, and a `StreamTransport` that turns the bytes a stream delivers into the messages a `Transport` hands out.

**One bidirectional stream per connection carries every message**, in both directions, framed as a 4-byte little-endian length followed by the message. The client opens it; the server accepts that one and refuses any other. An empty message is legal, as it is on the loopback. A message longer than `MAX_MESSAGE_BYTES` closes the connection, as a malformed message does today: the sender refuses to send it and closes, and a receiver that reads a longer length closes. A peer that sends faster than the game takes messages is cut off once 8 MiB of messages wait unread (`MAX_QUEUED_BYTES`).

The stream is reliable and ordered, which is exactly what `Transport` promises and what the game code assumes. A loss on a reliable stream would stall every later snapshot (head-of-line blocking), but localhost does not lose packets. Snapshots on datagrams, and events with acknowledgements, are the out-of-process split's to design. ADR-010 already left them there.

**Certificates: an ephemeral one, pinned.** QUIC always runs TLS 1.3, and Schannel needs a certificate with a private key.

- **The server creates a self-signed certificate at start-up**, with `CertCreateSelfSignCertificate` and a CNG key from the Windows SDK. The certificate is never written to a file or a certificate store.
- **The key is the persisted one, from the start.** Schannel signs the handshake in LSASS, which cannot reach a key that lives only in the game's process, so the key is a 2048-bit RSA key in the user's key store, created once and named for the game, as MsQuic's own self-signed certificates do. It can sign and cannot be exported.
- **The client is handed that certificate's DER bytes in the process**, not a hash of them: the bytes are already in the process, and comparing them whole needs no hashing code. It accepts the server only if the presented certificate is the same, byte for byte, checked in `QUIC_CONNECTION_EVENT_PEER_CERTIFICATE_RECEIVED`. A different certificate, no certificate or an empty pin fails the handshake.
- **Validation is never turned off without the pin.** `NO_CERTIFICATE_VALIDATION` is set only together with `INDICATE_CERTIFICATE_RECEIVED` and the comparison, in a configuration only `QuicClientTransport` can use.

**Threads stay out of the game.** MsQuic calls back on its own worker threads.

- **Receiving.** The transport assembles frames on those threads and queues whole messages under a mutex.
- **Sending.** `Send` copies the message into a buffer that lives until `QUIC_STREAM_EVENT_SEND_COMPLETE`.
- **The game loop is unchanged.** It still polls `Receive` once a tick on one thread, as it does the loopback today.
- **Closing.** `Close` finishes the stream gracefully, so what was sent before it still arrives. `IsOpen` turns false as soon as either end starts the shutdown, not only at `SHUTDOWN_COMPLETE`; messages that arrived before are still delivered. Destroying a transport shuts its connection down and waits, up to a second, for `SHUTDOWN_COMPLETE` before it frees anything.

**The play build** starts the listener, connects its one client and wraps both ends in `DelayedTransport`, so F8 adds delay each way on top of the real stack, as it did over the loopback. The server's ends join it between ticks, as the listener accepts them. The loopback is no longer in the play build. `InterstellarOutpost.exe --quic-check` runs the connection end to end without a window, and CI runs it after the tests.

**Linking.** The executable imports MsQuic's `.targets`, which link `msquic.lib` and copy `msquic.dll` beside it, and links `ncrypt.lib` and `crypt32.lib` for the certificate. No test DLL calls MsQuic, so none needs it. That settles what ADR-005 left open about linking.

| Constant | Start | Intent |
|---|---|---|
| `MAX_MESSAGE_BYTES` | 65 536 | About 2,600 sensed ships at 25 bytes each: far above any snapshot this slice sends. Larger means a hostile or broken peer |
| `QUIC_IDLE_TIMEOUT_MS` | 10 000 | A connection that has gone quiet is closed |
| `QUIC_KEEP_ALIVE_MS` | 2 000 | Well inside the idle timeout |
| ALPN | `interstellar-outpost/1` | Names the protocol, so an incompatible build is refused at the handshake |

---

## 4. The safe zone — *built; [ADR-017](ADR/ADR-017-safe-zone.md); the size settled 2026-12-13 (§0)*

**The zone is a place, not the sector's setting.** `ZoneKind` stays, but a sector is PvP everywhere outside a list of safe zones (`SafeZones`, in `GameLogic`; `FlightServer` defaults to PvP with the MVP's list). A safe zone is a footprint rectangle grown by `SAFE_ZONE_TILES`: a point is inside it when its distance from the rectangle is `SAFE_ZONE_TILES` or less. This slice has one, round the Starbase (6 × 6 at 37, 22). It spans x 25–55 and y 10–40 with rounded corners. That is about 30 % of the 48 × 48 field, and it runs past the field's east edge.

**The rule: nobody inside a safe zone damages or is damaged.**

- `CanDamage` reads `Combatant::inSafeZone` of the attacker and the target, and returns false if either is set.
- **No firing out of safety.** A shot from a ship inside the zone does no damage.
- **No sheltering just inside the edge.** A ship inside the zone takes none.
- **Shots and rams follow from it.** A shot sweeps through any ship it cannot damage, as it does today. Ships that cannot damage each other pass through each other rather than ram.
- **Where a ship stands.** For shots and rams it is the ship's centre at the moment of the hit: the target's where the shot enters its square, the shooter's where it stands that tick, not where it stood when it fired.

Outside every safe zone the PvP rule applies: anyone but your own ships. Drones are of another faction and nobody controls them, so for the one human player nothing outside the zone changes from MVP 2. The new rule shows only at the zone's edge, and among the simulated sessions.

**Drones respect it.** A drone does not take a player inside a safe zone as its target, and it breaks off an attack when its target enters one. That is the same test as its leash, made sooner.

**Placement changes.**

- **The start point moves inside the zone.** `SHIP_START_WORLD` was (24, 24), just outside it. It is now (47, 25): four tiles east of the Starbase's deck, inside the zone, and 11 or more tiles from every other footprint, so the player arrives and comes back in safety.
- **Two drone routes move out.** Routes B (37–45, 6–18) and C (36–44, 32–42) passed 4 tiles from the deck, inside the zone. They are now 10 × 5 loops at x 35–45, y 3–8 and y 42–47: 14 tiles from the deck, two beyond the zone's edge, and still inside the field. They keep `DroneRoutes.h`'s rules: 3 tiles off every footprint, and more than `DRONE_AGGRO_TILES` from the start point. ADR-017 records the measured clearances.

**Nothing marks the edge on screen.** HUD and UI are out of this slice, so the player learns where the edge is when the drones stop shooting. That is the known cost. A drawn edge is the owner's call when the interface is designed. *Since the HUD (step 6), the minimap draws the zone with its edge ([`HUD.md`](HUD.md) §4); nothing marks it in the world itself.*

| Constant | Start | Intent |
|---|---|---|
| `SAFE_ZONE_TILES` | 12 | The owner's figure (§0), tuned by feel |

---

## 5. Factions in their colours — *built; [ADR-018](ADR/ADR-018-faction-colors.md); the colours settled 2026-12-13 (§0)*

**The engine swaps one colour ramp for another and knows nothing of factions** (R9).

- **The renderer's ramp table.** `SpriteRenderer::SetColorRamps` takes a source ramp of four colours and up to eight replacement ramps, which the game gives at start-up; they reach the pixel shader as a root constant buffer.
- **Per sprite.** A `SpriteInstance` gains a `rampIndex`; 0 draws the sprite as baked, N the Nth replacement.
- **The pixel shader** compares each texel's colour with the source ramp, within half a step of 8 bits, and swaps any match for the same step of the instance's ramp. The match is exact (the shader recovers each 8-bit channel by rounding, and only an identical colour matches) because the bake writes uncompressed `B8G8R8A8_UNORM` (ADR-001) and the palette is locked.

The outline, the orange stripe and the blue engine glow are on other colours and stay as drawn, as `Design.md` says.

**The game maps factions to ramps** in `GameApp`. The table is the eight approved ramps in `Design.md`'s order, with Grey first: it is the hull as drawn, so it is index 0 and means no swap. The own ship's faction comes from its own `SensedShip`, and `SnapshotTimeline::FactionOf` lets a destroyed ship's debris take its faction's ramp. The source is the four hull steps `#394a50` `#819796` `#a8b5b2` `#c7cfcc`. `PLAYER_FACTION` draws Navy and `ENEMY_FACTION` Red. The faction is already in every snapshot (ADR-010), so nothing on the wire changes.

**What is recoloured.** Ships, their damage overlays (which sit on the hull) and their debris. Only part of the debris and damage art is on the hull's steps (about half and a quarter of their pixels; the rest is the older greys, which stay), so a recoloured wreck is part grey until that art is moved up the ramp like the ships' (ADR-018). *2026-12-13: the debris art is moved (every pixel on the four hull steps); the damage art's greys are smoke and stay, see ADR-018's note.* Effects that are not hull (explosions, shields, the FTL flash) stay as drawn. Stations keep Grey until stations have owners.

---

## 6. Scale fixes — *built; [ADR-020](ADR/ADR-020-sensor-and-ram-grid.md)*

**Built as ADR-020 describes, with the server's bytes proven identical before and after (digests in the ADR): sensor coverage once per faction per tick, a grid for the sensors and the rams with the old pair order kept, each ship encoded once per snapshot, and a cheap reach test ahead of each shot's sweep. At 200 sessions the median tick fell 1.9 times (Clustered) and 2.7 times (Spread) and the p99 2.9 and 5.6 times. Bandwidth is untouched and stays the owner's, set after the owner's Release measurement on Windows. Who counts as an ally was answered on 2026-12-13 (a group, not the faction) and is not built.** What follows is the plan as it was written; where the build differs, the ADR says so.

This step exists because the arithmetic already says the current server will not reach "hundreds" when everyone is in one fight. It holds **only what the measurement confirms**, and its ADR quotes the figures before and after.

- **Shared sensors are cubic when a faction is large.** The cost comes from `FlightServer::SendSnapshots` and `UpdateSensed` (`GameLogic/SensorRange.cpp`).
  - On each snapshot tick, each of N players tests every ship against every observer of their faction. It also searches the previous snapshot's list for every ship, for the hysteresis.
  - With the whole sector in one faction, that is about 2·N³ tests: 2 million at N = 100 and 31 million at N = 250, twenty times a second.
  - **Spread over eight factions the premise is weaker than it looks.** A member of a faction senses everything within range of **any ally anywhere in the sector**. With eight factions and hundreds of pilots, the allies' circles together cover most of the sector, so each session still senses most ships, and spreading the pilots out buys little. ADR-016 has the measured figures: at 400 sessions, 338 ships sensed per snapshot on average in Spread.
  - **Answered by the owner, 2026-12-13:** allies who share sensors are **a smaller group the player is in, such as a fleet or a squad, not the whole faction** (`Design.md` §1, Sensors). How a group forms and how large it may be is open (`Design.md` §2). **What it implies for the next slice:** sensors are shared by group, not by faction, so the measured 85 % of the sessions sensed at 400 in Spread (ADR-016) falls, because the circles that cover the sector are the group's, not the faction's. Coverage is then computed once per group, and there are more, smaller ones than ADR-020's once per faction. **Nothing is built yet:** the server still shares sensors by faction (ADR-020).
  - **The likely fix:** compute sensor coverage **once per faction**, not once per player, because allies share it. Hold the previous snapshot's set as a sorted vector or a bitset rather than searching a list. With a uniform grid of `SENSOR_RANGE_TILES` cells, each ship is then tested only against observers in its own and the neighbouring cells.
- **Rams are quadratic.** `ResolveRams` tests every pair of ships every tick: 31,000 pairs at N = 250. The same grid fixes it.
- **The snapshot grows with what is sensed.** At about 25 bytes a ship, a clustered N = 250 snapshot is about 6 KB. That is 125 KB a second per player and about 31 MB a second leaving the server. This is arithmetic from ADR-010's figure, and §2 measures it. **Quantized positions** and **velocities sent only when they change** are the candidate fixes. Each would be a new message kind (ADR-010). Whether either is needed depends on the measured bytes against a figure the owner sets (§0).

A spatial grid was deferred by ADR-010 "until a measurement says it has to", and this is that measurement.

---

## 7. Done means — *proposed*

On the owner's machine, built through the solution in Debug and Release, run and looked at:

1. The game starts and plays exactly as MVP 2 does, over QUIC. F8 still cycles the delay, and at 0 ms nothing has changed from the loopback build.
2. The Frigate is Navy and the drones are Red. Damage stages and debris carry the colour; explosions, shields, the FTL flash, the stripe and the engine glow don't.
3. The Frigate starts beside the Starbase. Inside the safe zone, shots from a drone pass through it and its own shots pass through drones. Rams don't happen there. A drone that was chasing it breaks off at the edge.
4. Outside the zone, everything is as in MVP 2.
5. `--measure` runs in Release, in both layouts and over both transports, at 25, 50, 100, 200 and 400 sessions, and the figures go into the step's ADR as a table:

   | Sessions | Layout | Transport | Tick p50 / p99 µs | Ticks that fit in 16.7 ms at p99 | Bytes / session / s | Sensed / snapshot | Server CPU % |
   |---|---|---|---|---|---|---|---|

   The owner sets the load target from that table (§0). §6 is then built to it and measured again.
6. Tests cover:
   - `MessageFramer`: split and joined frames, the length limit, a truncated frame;
   - `QuicListener` and `QuicClientTransport` on localhost, run in CI on Windows: a round trip, a refused certificate, closing from either end, and messages in order under a burst;
   - `CanDamage` with each side inside and outside a safe zone, and the zone test at the rounded corner;
   - drones breaking off at the zone;
   - the ramp swap's colour match, decided on the CPU as a function of the colours (the shader repeats it);
   - `SimulatedPilot` reproducing from its seed;
   - the measurement run's figures on a small run.
7. The checkers pass, and nothing third-party is linked beyond ADR-005's MsQuic.

---

## 8. Steps — *proposed*

Each step is a PR of its own, merged before the next starts, with its ADR in the same commit (AGENTS.md §6).

| Step | What | Why in this order |
|---|---|---|
| 1 | Simulated sessions and `--measure` over the loopback (§2). The first figures go into the ADR. *Built.* | It measures the current server before anything is changed, which is the baseline §6 needs. |
| 2 | MsQuic on localhost (§3), the play build and `--measure` both. *Built ([ADR-019](ADR/ADR-019-quic-on-localhost.md)).* | The biggest unknown: this Linux container can't run Schannel QUIC, so CI on Windows and the owner's machine are its first real runs. Starting it early leaves time if the certificate fallback is needed. |
| 3 | Scale fixes (§6), measured before and after over both transports. *Built over loopback ([ADR-020](ADR/ADR-020-sensor-and-ram-grid.md)); the QUIC figures, on the fixed server, are in ADR-019.* | It needs step 1's baseline and step 2's stack cost. |
| 4 | The safe zone, the moved start point and drone routes (§4). *Built.* | Server rules only. Independent of 2 and 3. |
| 5 | Faction colours (§5). *Built.* | Renderer only. Independent of all of the above. |
| 6 | The HUD, added at the owner's request on 2026-12-13: top bar, minimap and ship panel, with DirectWrite text. *Built; [`HUD.md`](HUD.md), [ADR-021](ADR/ADR-021-hud-and-directwrite-text.md).* | Client only. Independent of all of the above. |

Steps 4 and 5 are small and can go before 3 if the measurement asks for a pause to decide the target.
