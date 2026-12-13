# ADR-016 — Simulated sessions and the `--measure` run

**Status:** accepted, 2026-12-13. Step 1 of MVP 3 ([`MVP-Network.md`](../MVP-Network.md) §2). Builds on ADR-006's in-process server, ADR-010's snapshot and shared sensors and ADR-013's `FlightClient`. Changes nothing on the wire.

## Context

MVP 2 tested the server with one pilot over an in-memory link. The owner wants a load target for "hundreds" of players (§0), and sets it from measurements, so the server has to be measurable before anything is changed in it. This step builds the means and records the first figures, which are the baseline the scale fixes (§6) are measured against.

## Decision

- **A simulated session is a client with no window** (`GameApp/SimulatedSession`). It owns a `FlightClient`, so it sends commands and decodes snapshots through the code a player's client uses, and a `SimulatedPilot`. Each `Tick` it drains every snapshot that has arrived, then sends one command made from the latest snapshot, or a neutral one before the first. It does no prediction and no drawing.
  - **Decode is timed apart from the server.** Each `FlightClient::Receive` that yields a snapshot is timed with `std::chrono::steady_clock`, in nanoseconds, into a `Neuron::TickStatistics`. That includes taking the message from the transport. It is client cost and is never added to the server's tick.
  - **A malformed snapshot is detectable** because `FlightClient::Receive` closes the connection on one, so `IsConnected()` turns false. The server closing a connection shows the same way. The run does not tell the two apart; either fails it.
  - **"Ships sensed" counts what the message lists**, the session's own ship included, so a snapshot of only the own ship is 1.
- **`SimulatedPilot`** flies by the latest snapshot and asks only for what a player can: a throttle step, a turn step and the trigger. It holds a throttle setting (a random target speed from 1 tile/s to the maximum, reached by raising or lowering within 0.15 tile/s) for a random 1 to 4 seconds (60 to 240 calls), steers for a random point inside its area, and picks a new point when within 2 tiles of it or when the hold runs out. The point is always inside the area, so a pilot outside it flies back in. It fires when another sensed ship is within half a facing step (11.25 degrees) of its nose and within 12 tiles, the laser's range (`LASER_LIFETIME_TICKS` × `LASER_SPEED_TILES_PER_SECOND` ÷ 60). The generator is SplitMix64, a copy of `DelayedTransport`'s written in the pilot's own `.cpp`; one seed and one run of snapshots give one run of commands. The command's `sequence` is left at 0, because the client numbers commands.
- **`FlightServer::Connect` takes an arrival point**, `SHIP_START_WORLD` by default. The pilot keeps it, and its ship arrives there and comes back there after destruction. Nothing else in the server changed.
- **`Neuron::CountingTransport`** wraps a `Transport` and counts messages and bytes each way. A `Send` that fails is not counted. The run wraps the server's end of each connection, so the bytes it sent are the snapshots' size, the message as encoded and before any framing a network transport adds.
- **`Neuron::TickStatistics`** collects `std::int64_t` samples in whatever unit the caller times in, and gives count, mean, median (the mean of the middle two for an even count) and the nearest-rank percentile: the `ceil(p / 100 × n)`-th smallest sample, computed in integers. Empty gives 0.
- **`InterstellarOutpost.exe --measure <sessions> <clustered|spread> <loopback|quic> <seconds>`** (`InterstellarOutpost/MeasureRun`, portable C++ with no Windows headers; `Main.cpp` only attaches a console and calls it, before a window or device exists). It builds the server as `Main` does (default snapshot interval, the four drones of `DroneRoutes.h`) and connects N sessions, each over a `LoopbackTransport` pair with the server's end counted. Sessions arrive at points drawn from one seeded SplitMix64 (seed `0x5EED0100`) inside their layout's area; session *i*'s pilot is seeded `0x5EED0003 + i`.
  - **Layouts.** Clustered is a 32 × 32 tile square centred at world (-30, 24); Spread is 256 × 256 centred at (-160, 24). Both are west of the station field (x from 0) and of the safe zone MVP 3 step 4 adds (x from 25), and 20 or more tiles from the nearest drone route (A, whose west edge is x = 6), so the sessions arrive clear of every drone and station. The pilot's area is the same square.
  - **Loop.** 600 ticks of warm-up, then `seconds × 60` measured ticks, with no sleeping. Each tick every session ticks, then `server.Tick()` is timed with `steady_clock` (the performance counter under MSVC). The session statistics and the byte counters are zeroed at the end of the warm-up.
  - **Output.** One line to standard output and one appended to `measure.csv` beside the executable (a header first when the file is new): sessions, layout, transport, measured ticks, tick p50 and p99 in µs, `16667 / p99` as the ticks that fit in a 16.7 ms frame at p99, snapshot bytes per session per simulated second (bytes the server sent in the measured ticks ÷ sessions ÷ seconds), mean ships sensed per snapshot (over all sessions), and the client's decode p50 in µs (over every session's samples together).
  - **Exit codes.** 0; 1 if any session disconnected or got a malformed snapshot (checked after every tick) or the CSV could not be written; 2 for `quic` ("quic transport not built yet", until step 2); 64 for bad arguments, after a usage line. The executable has the Windows subsystem, so a shell sees the exit code only if it waits for it (`start /wait`, or `Start-Process -Wait -PassThru`).

## First baseline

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
- Loopback figures leave out what a real stack adds: framing, MsQuic's threads and the kernel. The `quic` transport is step 2, and the table in §7 gains its CPU column then.
- `TickStatistics` keeps every sample and sorts a copy to answer, which suits a run that is asked once at the end and not a gauge read every frame.

## Left open

- The load target, which is the owner's to set from the table once the Release figures replace this one (§0).
- How a layout with real locality is built, given that allies always sense each other (above).
