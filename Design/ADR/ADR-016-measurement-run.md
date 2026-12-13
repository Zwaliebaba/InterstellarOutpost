# ADR-016 — Simulated sessions and the `--measure` run

**Status:** accepted, 2026-12-13. Step 1 of MVP 3 ([`MVP-Network.md`](../MVP-Network.md) §2). Builds on ADR-006's in-process server, ADR-010's snapshot and shared sensors and ADR-013's `FlightClient`. Changes nothing on the wire. Amended 2026-12-13 after steps 4 and 5 merged: pilots have factions, the baseline is measured again on the merged tree and profiled, and the old table is kept below it. Amended again 2026-12-13 by step 2 ([ADR-019](ADR-019-quic-on-localhost.md)): the `quic` transport is built, paced at 60 Hz, with a server CPU column; its figures are in ADR-019.

## Context

MVP 2 tested the server with one pilot over an in-memory link. The owner wants a load target for "hundreds" of players (§0), and sets it from measurements, so the server has to be measurable before anything is changed in it. This step builds the means and records the first figures, which are the baseline the scale fixes (§6) are measured against.

## Decision

- **A simulated session is a client with no window** (`GameApp/SimulatedSession`). It owns a `FlightClient`, so it sends commands and decodes snapshots through the code a player's client uses, and a `SimulatedPilot`. Each `Tick` it drains every snapshot that has arrived, then sends one command made from the latest snapshot, or a neutral one before the first. It does no prediction and no drawing.
  - **Decode is timed apart from the server.** Each `FlightClient::Receive` that yields a snapshot is timed with `std::chrono::steady_clock`, in nanoseconds, into a `Neuron::TickStatistics`. That includes taking the message from the transport. It is client cost and is never added to the server's tick.
  - **A malformed snapshot is detectable** because `FlightClient::Receive` closes the connection on one, so `IsConnected()` turns false. The server closing a connection shows the same way. The run does not tell the two apart; either fails it.
  - **"Ships sensed" counts what the message lists**, the session's own ship included, so a snapshot of only the own ship is 1.
- **`SimulatedPilot`** flies by the latest snapshot and asks only for what a player can: a throttle step, a turn step and the trigger. It holds a throttle setting (a random target speed from 1 tile/s to the maximum, reached by raising or lowering within 0.15 tile/s) for a random 1 to 4 seconds (60 to 240 calls), steers for a random point inside its area, and picks a new point when within 2 tiles of it or when the hold runs out. The point is always inside the area, so a pilot outside it flies back in. It fires when another sensed ship is within half a facing step (11.25 degrees) of its nose and within 12 tiles, the laser's range (`LASER_LIFETIME_TICKS` × `LASER_SPEED_TILES_PER_SECOND` ÷ 60). The generator is SplitMix64, a copy of `DelayedTransport`'s written in the pilot's own `.cpp`; one seed and one run of snapshots give one run of commands. The command's `sequence` is left at 0, because the client numbers commands.
- **`FlightServer::Connect` takes an arrival point**, `SHIP_START_WORLD` by default, **and a faction**, `PLAYER_FACTION` by default. The pilot keeps both: its ship arrives there, comes back there after destruction, and is of that faction. Nothing else in the server changed in this step. (The faction is the amendment: see below.)
  - **A pilot's sensors are those of its own faction.** `ObserversWorld` took every `PLAYER_FACTION` ship as an observer for every pilot, which was right while every pilot was in that faction. It now takes the ships of the pilot's own faction, so pilots of different factions do not share sensors. The first baseline below was measured before either change.
- **`Neuron::CountingTransport`** wraps a `Transport` and counts messages and bytes each way. A `Send` that fails is not counted. The run wraps the server's end of each connection, so the bytes it sent are the snapshots' size, the message as encoded and before any framing a network transport adds.
- **`Neuron::TickStatistics`** collects `std::int64_t` samples in whatever unit the caller times in, and gives count, mean, median (the mean of the middle two for an even count) and the nearest-rank percentile: the `ceil(p / 100 × n)`-th smallest sample, computed in integers. Empty gives 0.
- **`InterstellarOutpost.exe --measure <sessions> <clustered|spread> <loopback|quic> <seconds>`** (`InterstellarOutpost/MeasureRun`, portable C++ with no Windows headers; `Main.cpp` only attaches a console and calls it, before a window or device exists). It builds the server as `Main` does (default snapshot interval, the four drones of `DroneRoutes.h`) and connects N sessions, each over a `LoopbackTransport` pair with the server's end counted. Sessions arrive at points drawn from one seeded SplitMix64 (seed `0x5EED0100`) inside their layout's area; session *i*'s pilot is seeded `0x5EED0003 + i`.
  - **Factions (amendment).** Clustered puts every session in `PLAYER_FACTION`: one side and one fight, the worst case. Spread deals sessions round-robin to eight player factions, `PLAYER_FACTION` and the values 2 to 8, because the design has eight faction colors and an ally is a ship of the same faction in this slice. It never uses `ENEMY_FACTION` (1), the drones' side: a pilot in it would share the drones' sensors. Under PvP (ADR-017) sessions of any faction fight each other and the drones: `CanDamage` compares player ids, not factions, once a player is involved, and a drone's choice of target goes through `CanDamage`; both read in the code and covered by a test.
  - **Layouts.** Clustered is a 32 × 32 tile square centred at world (-30, 24); Spread is 256 × 256 centred at (-160, 24). Both are west of the station field (x from 0) and of the safe zone MVP 3 step 4 adds (x from 25), and 20 or more tiles from the nearest drone route (A, whose west edge is x = 6), so the sessions arrive clear of every drone and station. The pilot's area is the same square.
  - **Loop.** 600 ticks of warm-up, then `seconds × 60` measured ticks, with no sleeping over the loopback. Over QUIC (step 2) tick *n* starts no earlier than *n* / 60 s after the first, so the run takes the simulated time in wall time. Each tick every session ticks, then `server.Tick()` is timed with `steady_clock` (the performance counter under MSVC). The session statistics and the byte counters are zeroed at the end of the warm-up.
  - **Output.** One line to standard output and one appended to `measure.csv` beside the executable (a header first when the file is new): sessions, layout, transport, measured ticks, tick p50 and p99 in µs, `16667 / p99` as the ticks that fit in a 16.7 ms frame at p99, snapshot bytes per session per simulated second (bytes the server sent in the measured ticks ÷ sessions ÷ seconds), mean ships sensed per snapshot (over all sessions), and the client's decode p50 in µs (over every session's samples together). Over QUIC a last column, the server's CPU as a percentage of one core (empty for the loopback); see "Over QUIC" below.
  - **Exit codes.** 0; 1 if any session disconnected or got a malformed snapshot (checked after every tick) or the CSV could not be written; 2 when the transport cannot be set up (until step 2, for any `quic` run: "quic transport not built yet"; since, when MsQuic cannot start or a session cannot connect); 64 for bad arguments, after a usage line. The executable has the Windows subsystem, so a shell sees the exit code only if it waits for it (`start /wait`, or `Start-Process -Wait -PassThru`).

## Baseline on the merged tree (steps 4 and 5 in, eight factions in Spread)

**Same machine and procedure as the first baseline below: Linux container, g++ 13.3 `-O2 -DNDEBUG`, 4-core Intel Xeon at 2.10 GHz, loopback, 10 simulated seconds (600 measured ticks) a run, `MeasureRun.cpp` built with the portable sources against a throwaway `main` kept outside the repository. Not the owner's machine; the owner's Release figures replace it.** Each cell is the median of three runs, taken with the tree at the commit that adds the factions to `--measure`. `uptime` before each of the three batches (a batch is one run of every cell): load averages 1.68, 2.16, 3.96; 1.83, 2.14, 3.87; 1.95, 2.12, 3.78 (1, 5 and 15 minutes). The first baseline ran at 9 to 12 on the same four cores, so the p99 figures here are less preempted than those, though not free of it. Bytes and sensed counts were identical in all three runs of every cell (the run is seeded and has no clock in it).

| Sessions | Layout | Tick p50 / p99 µs | Ticks that fit in 16.7 ms at p99 | Bytes / session / s | Sensed / snapshot | Client decode p50 µs |
|---|---|---|---|---|---|---|
| 25 | clustered | 26.0 / 150.5 | 110.7 | 15,133 | 19.2 | 0.9 |
| 25 | spread | 12.5 / 68.3 | 244.0 | 4,173 | 5.5 | 0.3 |
| 50 | clustered | 77.8 / 451.0 | 37.0 | 27,710 | 32.6 | 1.6 |
| 50 | spread | 39.2 / 228.0 | 73.1 | 9,786 | 15.9 | 0.6 |
| 100 | clustered | 206.8 / 1,422.3 | 11.7 | 51,361 | 58.8 | 2.9 |
| 100 | spread | 162.4 / 1,225.0 | 13.6 | 29,559 | 51.3 | 1.7 |
| 200 | clustered | 643.2 / 5,783.4 | 2.9 | 95,620 | 106.3 | 5.3 |
| 200 | spread | 710.7 / 7,730.1 | 2.2 | 76,156 | 133.8 | 4.1 |
| 400 | clustered | 1,921.7 / 21,954.8 | 0.8 | 184,992 | 194.5 | 11.3 |
| 400 | spread | 3,512.2 / 43,486.6 | 0.4 | 201,682 | 338.2 | 11.7 |

What this table shows, and what it does not:

- **Spread now has some locality, and loses it as the sector fills.** Sensed per snapshot is 5.5 of 25 sessions, 15.9 of 50 and 51.3 of 100, then 133.8 of 200 and 338.2 of 400. The first baseline had every session sense every other. With eight factions of 50 sessions each in a 256 × 256 area, a session senses everything within 24 tiles of any ally anywhere, and those circles cover most of the area: at 400 a session is sent 85 % of the sessions. Spread's p50 tick at 400 is 1.8 times Clustered's and its p99 twice, and its bytes are higher, so **at 400 the "busy sector" is the more expensive layout**.
- **Clustered's sensed count falls short of the session count (194.5 of 400, 106.3 of 200) and its cost is lower than before (p50 1,922 µs at 400 against 3,151).** The sessions now fight, so the explanation I take is that ships are destroyed and the snapshot omits them until they return after `RESPAWN_TICKS`. I did not count live ships, so this is a reading and not a figure; the first baseline's note that Clustered shows 0.1 more than N for a drone no longer applies.
- **The tick still grows faster than the sessions.** Clustered's median multiplies by 3.1 and then 3.0 from 100 to 200 to 400 sessions; Spread's by 4.4 and then 4.9, which is quadratic and a little over. At 200 sessions the p99 tick is 5.8 ms (Clustered) and 7.7 ms (Spread), a third to a half of a 60 Hz frame; at 400 it is 22 ms and 43 ms, more than one frame and then two and a half.
- **Bytes per session** are a record per ship sensed plus events, so they follow sensed per snapshot: 4,173 to 201,682 over Spread's range. They are below the first baseline's at every size in both layouts (at 400, 184,992 and 201,682 against 296,744 and 232,392).
- **The share of tick time spent in snapshot ticks against the other ticks was not measured.** The run times a tick as a whole (see "What this forecloses"). The p50 is a tick that sent no snapshot and the p99 a snapshot tick (every third tick is one, which is more than 1 % of the ticks), so the gap between them, 9 times at 200 clustered and 11 times at 200 spread, says where the cost sits, and the profile below says what in it.

### Where the time goes

**`gprof` (the container has no `perf`), g++ 13.3 `-O2 -DNDEBUG -pg`, flat profile of one run of 200 sessions, loopback, 10 simulated seconds (the 600 warm-up ticks are in it too), one run each layout.** The profile covers the whole process, the sessions' own work included, and only code in the executable: the C library (`memcpy`, `malloc`, `free`) is not in it. Instrumented, the runs were slower than the table's (p50 1,191 and 1,705 µs for these two against 643 and 711), so read the shares and not the seconds. Client-side functions are marked (client). Total sampled time is about 1.65 s clustered and 2.2 s spread. **Top 10 by self time, verbatim from `gprof -b -p`** (the names are cut after the signature's first line, the argument spans abbreviated):

Clustered, 200 sessions:

```
  %   cumulative   self              self     total
 time   seconds   seconds    calls   s/call   s/call  name
 17.58      0.29     0.29    80000     0.00     0.00  Game::UpdateSensed(...)
 13.33      0.51     0.22 24702592     0.00     0.00  Game::FirstEntry(Neuron::WorldVector, Neuron::WorldVector, std::span<Neuron::WorldRect const>)
  7.27      0.63     0.12 51336000     0.00     0.00  Neuron::ByteWriter::WriteFloat(float)
  7.27      0.75     0.12  8926400     0.00     0.00  Game::Durability::HullPercent() const
  6.67      0.86     0.11      400     0.00     0.00  Game::FlightServer::SendSnapshots()
  5.45      0.95     0.09 55707400     0.00     0.00  Neuron::ByteWriter::WriteUint8(unsigned char)
  5.45      1.04     0.09 34076800     0.00     0.00  Neuron::ByteWriter::WriteUint32(unsigned int)
  4.85      1.12     0.08 51219200     0.00     0.00  Neuron::ByteReader::ReadFloat(float&)              (client)
  4.24      1.19     0.07   320000     0.00     0.00  Game::FlightServer::ObserversWorld(Game::FlightServer::Pilot const&) const
  3.03      1.24     0.05    80000     0.00     0.00  Game::Encode(Game::SectorSnapshot const&)
```

Spread, 200 sessions:

```
  %   cumulative   self              self     total
 time   seconds   seconds    calls   s/call   s/call  name
 34.55      0.76     0.76    80000     0.00     0.00  Game::UpdateSensed(...)
 15.91      1.11     0.35      400     0.00     0.00  Game::FlightServer::SendSnapshots()
  5.91      1.24     0.13 17229422     0.00     0.00  Game::FirstEntry(Neuron::WorldVector, Neuron::WorldVector, std::span<Neuron::WorldRect const>)
  5.00      1.35     0.11 42507348     0.00     0.00  Neuron::ByteWriter::WriteFloat(float)
  4.55      1.45     0.10 50674130     0.00     0.00  Game::SafeZones::InSafeZone(Neuron::WorldVector) const
  4.55      1.55     0.10     1200     0.00     0.00  Game::FlightServer::ResolveRams()
  4.09      1.64     0.09 10095317     0.00     0.00  Game::Durability::HullPercent() const
  3.64      1.72     0.08 42388136     0.00     0.00  Neuron::ByteReader::ReadFloat(float&)              (client)
  3.18      1.79     0.07   239400     0.00     0.00  Game::SimulatedPilot::Next(Game::SectorSnapshot const&)  (client)
  2.73      1.85     0.06 49692633     0.00     0.00  Game::ShipBoundsWorld(Neuron::WorldVector, float)
```

(`UpdateSensed(...)` stands for `UpdateSensed(std::span<unsigned int const>, std::span<Game::SensorContact const>, std::span<Neuron::WorldVector const>)`; gprof printed the dynamic-extent form of each span. The `(client)` marks are mine.)

What it says, for step 3:

- **Sensors dominate and rise with Spread.** `UpdateSensed` is 17.6 % of clustered samples and 34.6 % of spread, and `SendSnapshots`' own time, which holds the loop over every pilot's sensed ships and `HullPercent` calls, adds 6.7 % and 15.9 %. `ObserversWorld` is a further 4.2 % in clustered (it is outside Spread's top ten). `UpdateSensed` ran 80,000 times in both runs: 400 snapshot ticks × 200 pilots.
- **Shots are the next cost in a fight.** `FirstEntry`, the segment sweep, is 13.3 % of clustered samples (24.7 million calls) and 5.9 % of spread (17.2 million). The call graph of the spread run shows all of them coming from `LaserShots::Travel`, which tests each shot against the stations and against every ship's bounds. I read the clustered figure the same way, since `Travel` is `FirstEntry`'s only caller in the tree, but only the spread run's call graph was kept.
- **Rams are the quadratic term, as §6 said.** In the spread run's call graph `ResolveRams` accounts for 49.2 million of `SafeZones::InSafeZone`'s 50.7 million calls and 49.2 million of `ShipBoundsWorld`'s 49.7 million, which is two of each per pair of ships per tick (200 × 199 / 2 × 1,200 ticks = 23.9 million pairs). That makes `InSafeZone`, `ShipBoundsWorld` and `ResolveRams` itself about 11.7 % of Spread's samples including their callees. The safe-zone test inside the ram loop is a cost step 4 added.
- **Encoding is the second cost in Clustered.** `WriteFloat`, `WriteUint8`, `WriteUint32` and `Encode` are 21 % of clustered samples; in Spread `WriteFloat` and `WriteUint8` are 7 %. The matching decode in the sessions is client cost and outside the server tick.
- **`Durability::HullPercent`** is 8.9 and 10.1 million calls (7.3 % and 4.1 %), all from `SendSnapshots` in the spread run's call graph: one per ship sensed per pilot per snapshot.
- **Not a server cost**: of the ten rows, `ByteReader::ReadFloat` and `SimulatedPilot::Next` belong to the sessions.

## Over QUIC (step 2, [ADR-019](ADR-019-quic-on-localhost.md))

`--measure <n> <layout> quic <s>` runs the same server and sessions, each session on its own QUIC connection to a `QuicListener` on 127.0.0.1, pinned to the server's certificate, with the server's end wrapped in `CountingTransport` as before. The bytes are still the messages as encoded, before framing and before QUIC.

- **Paced.** The loop keeps to 60 ticks a second of wall time over QUIC. Unpaced, it ran 25 sessions' 720 ticks in about 0.1 s of wall time, faster than the stack delivers, and the sessions decoded no snapshot at all in the measured ticks (sensed per snapshot 0.0 against 18.4 over the loopback, in a 2-second run measured while building this). Pacing changes the tick figures too: a thread that sleeps between ticks starts each with colder caches. ADR-019's table carries a paced loopback beside both, measured with a scratch build that paces the loopback, so the stack's cost can be told from the pacing's.
- **Server CPU, % of one core.** The process's CPU time over the measured ticks, every thread, user and kernel (`GetProcessTimes` on Windows; `std::clock` on Linux, which is the process's CPU time over all its threads there and not under MSVC), minus the wall time the game thread spent in the sessions' `Tick()` calls, divided by the simulated seconds. That is the share of one core the server needs to keep up at 60 Hz, since the run takes the simulated time in wall time when it keeps up. What it counts as the server's:
  - the server's tick, its `Send` calls into MsQuic included, and the loop's own bookkeeping;
  - **all of MsQuic's worker threads, both ends' stack.** A process-wide counter cannot split them by connection, and the server's side of every message (encrypting and sending the snapshots, receiving the commands) is the larger half, since snapshots are most of the bytes. Counting all of it to the server makes the figure an **upper bound** on the server's CPU, which is the safe direction for a capacity figure.
  - What it takes out: the sessions' ticks, timed on a wall clock. Time the game thread was preempted inside them is taken out too, which understates the server; the clamp at zero was not reached in any of the runs in ADR-019, the lowest of which was 6.9 %.
  - Its limits: the counters tick at the scheduler's resolution on Windows (about 15.6 ms), which is small against a 10-second run; MsQuic's timers (acknowledgements, keep-alive) run on wall time, which matches the simulated time only because the run is paced. Empty for the loopback, where no thread but the game thread works and the tick figures already say it.

## First baseline (before step 4: one faction, PvE, no damage between sessions; superseded by the table above)

**Linux container, g++ 13.3 `-O2 -DNDEBUG`, a 4-core Intel Xeon at 2.10 GHz, loopback transport, 10 simulated seconds (600 measured ticks) a run. Not the owner's machine; the owner's Release figures replace it.** `MeasureRun.cpp` was compiled with the portable sources against a throwaway `main` (kept outside the repository), exactly as `Main` calls it. Each cell is the median of three runs. The container was shared with other work (load average 9 to 12 on 4 cores while these ran), so **the p99 figures are inflated by preemption, most at 50 to 100 sessions; read them as a ceiling and the p50 and the bytes as the stable ones.** The bytes and the sensed counts did not vary between runs.

| Sessions | Layout | Tick p50 / p99 µs | Ticks that fit in 16.7 ms at p99 | Bytes / session / s | Sensed / snapshot | Client decode p50 µs |
|---|---|---|---|---|---|---|
| 25 | clustered | 33.3 / 158.6 | 105.1 | 17,705 | 25.0 | 1.5 |
| 25 | spread | 14.2 / 133.7 | 124.7 | 14,433 | 25.0 | 0.9 |
| 50 | clustered | 69.6 / 497.3 | 33.5 | 35,815 | 50.0 | 2.2 |
| 50 | spread | 47.6 / 611.1 | 27.3 | 27,712 | 50.0 | 2.2 |
| 100 | clustered | 224.1 / 2,670.8 | 6.2 | 72,989 | 100.1 | 4.3 |
| 100 | spread | 111.6 / 1,749.6 | 9.5 | 54,976 | 100.0 | 3.2 |
| 200 | clustered | 768.1 / 12,489.7 | 1.3 | 147,244 | 200.1 | 8.7 |
| 200 | spread | 483.0 / 11,166.3 | 1.5 | 111,275 | 200.0 | 6.7 |
| 400 | clustered | 3,150.9 / 61,465.8 | 0.3 | 296,744 | 400.2 | 19.6 |
| 400 | spread | 2,248.4 / 59,543.6 | 0.3 | 232,392 | 400.0 | 15.2 |

What the table shows, and what it does not:

- **The tick grows faster than the sessions do.** From 100 sessions on, each doubling multiplies the clustered median by 3.4 and then 4.1 (224, 768 and 3,151 µs at 100, 200 and 400), against 2 for linear growth and 4 for quadratic, which is where §6's reading of the code put it. At 200 sessions the p99 tick is 11 to 12 ms, most of a 60 Hz frame, and at 400 it is several frames. This is the cost §6 is built to bring down. The p99 falls among the snapshot ticks: the server builds snapshots every third tick, which is more than 1 % of the ticks, and the median is a tick that sent none.
- **Sensed per snapshot is the whole faction in both layouts, so Spread is not the "busy sector" §2 described.** Every session is an observer, and an observer is always within range of itself, so under ADR-010's shared sensors every ship of the faction is sent to every player however far away. Sensed per snapshot is the session count in both layouts (the 0.1 over in clustered is a drone, which a session at the east edge of its area is within sensor range of). Spread's snapshots are smaller only because events (shots, hits, rams) are sensed by fewer observers, which is why its bytes are lower. A layout where sensor range limits what a player is sent needs more than one faction, or a change to the sensor rule; neither is this step's to make. §6's per-faction sensor fix is untouched by this: the cost it removes is the one measured here.
- **Nothing here is damage load.** Until step 4 the whole sector is PvE (`FlightServer`'s default zone) and every session is the player's faction, so sessions never hit, ram or destroy each other, and no ship of theirs is destroyed or returns. The four drones are of the other side but are 20 or more tiles from where the sessions fly (more than `DRONE_AGGRO_TILES`, 10), so they never attack. The server's work in these runs is flying, firing and sensing: the shots the pilots fire pass through allies (and strike stations only if they reach them, which is far east of both areas). The figures will rise by what shots striking ships, rams, destruction and returns cost once step 4 makes the sessions' fights count, and that rise is a second baseline.
- **Bytes per session grow linearly with the sessions**, because a snapshot is a record per ship sensed: 26 bytes × 20 snapshots a second is 520 bytes per ship per second, which is 13,000 at 25 sessions and 208,000 at 400, against 17,705 and 296,744 measured for clustered. The remainder is the events.

## What this forecloses

- A tick is timed as a whole. Where inside it the time goes (sensors, rams, encoding, the sends) is for the profiling step 3 needs, and nothing here splits it.
- The run measures one process with the clients in it. Their work is outside the timed region but shares the machine and its caches; the p99 includes anything that preempts the thread. A figure from a quiet machine, with the clients in a second process, would be lower, and is the out-of-process step's to take.
- Loopback figures leave out what a real stack adds: framing, MsQuic's threads and the kernel. Step 2 built the `quic` transport and the CPU column; see below.
- `TickStatistics` keeps every sample and sorts a copy to answer, which suits a run that is asked once at the end and not a gauge read every frame.

## Left open

- The load target, which is the owner's to set from the table once the Release figures replace this one (§0).
- Who counts as an ally for sensors: the whole faction, or a smaller group such as a fleet. Eight factions gave Spread some locality at 25 to 100 sessions and little by 400 (338 of 400 sensed), so a larger sector with this rule is not a local one. It is a design question for the owner (`MVP-Network.md` §6), and it sets what step 3 can fix.
  *2026-12-13: answered by the owner: a smaller group the player is in (a fleet or a squad), not the whole faction; how a group forms and its size are open. The 85 % at 400 above is the whole-faction rule's figure and falls under groups; nothing is built or re-measured. `Design.md` §1 Sensors, `MVP-Network.md` §6.*
