# ADR-022 — The world store: one file the server writes itself, a profile id, and `Hello`

**Status:** accepted, 2026-12-13. Step 1 of MVP 4 ([`MVP-Mining.md`](../MVP-Mining.md) §2, §2.1, §9), on the owner's decisions of that day (§0: 10 to 15). Settles §2.1's choice of engine. Changes the wire: a connection's first message is now `Hello`, and `FLIGHT_PROTOCOL_VERSION` exists, at 1. Answers ADR-006's "There is no protocol version, login or session yet". Amended the same day by the merge with step 2 ("The merge with step 2", below): the belt is kept, and every exit writes the last checkpoint.

## Context

From this MVP on the world is kept: a restart must find the player's Frigate and the drones as they were, a crash may lose a few seconds, and a save the game cannot read stops it with a message and is never overwritten (§0, 10 to 14). §0, 12 left the storage engine to an ADR comparing three things that come with Windows, so R14 stays closed: plain files the server writes itself, ESE (`esent.dll`) and winsqlite3 (`winsqlite3.dll`).

Two things had to exist before anything could be kept:

- **A player who outlives the connection.** Until now a pilot was a connection, numbered by the server (`Combat.h` had `using PlayerId = std::uint32_t`). A returning player needs a stable id that the client brings.
- **A way to measure a checkpoint.** §8, 8 asks for its cost on the tick thread and on the worker, beside MVP 3's columns.

This step keeps what exists today, the Frigate and the drones. The stockpile, the Miners and the rocks are added by the steps that build them (§9), each as a section of its own (below).

## Decision

### The engine: one versioned file, rewritten whole, replaced atomically

- **`Game::WorldStore`** (`GameLogic/WorldStore.h`) is the interface: `Save(bytes, error)` and `Load(bytes, error)` → `Loaded`, `Empty` (no save yet) or `Failed`. It moves bytes and knows nothing of their layout. `MemoryWorldStore` is the tests' store; `FileWorldStore(path)` is the game's.
- **`Neuron::WriteFileDurably`** (`NeuronCore/DurableFile.h`) is how the file store writes. On Windows it writes `<name>.tmp` with `CreateFileW(CREATE_ALWAYS)` and `WriteFile`, calls `FlushFileBuffers`, closes it and renames it over the old file with **`MoveFileExW(MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)`**. Elsewhere it does the same with `open`/`write`/`fsync`, `rename`, and an `fsync` of the folder, so the tests on Linux exercise the same sequence. A kill at any point leaves either the old file whole or the new one whole. A `.tmp` left behind by a kill is never read, and the next save overwrites it.
  - **`MoveFileExW`, not the `ReplaceFileW` §2.1 named.** From its documentation: `REPLACEFILE_WRITE_THROUGH` "is not supported", so `ReplaceFileW` gives no way to wait until the rename is on disk; it needs a file to replace, which the first save does not have, so the first save would need a second path; it merges the old file's ACLs, attributes and named streams into the new one, which a game's private save has no use for; and it has failure codes that leave the files half-swapped (`ERROR_UNABLE_TO_MOVE_REPLACEMENT`: "the replaced file no longer exists and the replacement file exists under its original name"). `MoveFileExW` on one volume is a rename, the same call whether or not the file exists, and `MOVEFILE_WRITE_THROUGH` "does not return until the file is actually moved on the disk".
  - **`Neuron::ReadWholeFile(path, maxBytes, …)`** reads it back: `Missing` when there is no file, `Failed` for anything else that is not a regular file of at most `maxBytes`, checked before it allocates.
- **`World.dat`** (`GameLogic/WorldRecord.h`): the magic `IOWD`, `WORLD_FORMAT_VERSION` (1), the payload's length, the payload, and a CRC-32 (`Neuron::Crc32`, IEEE, `NeuronCore/Checksum.h`) of everything before it. Little-endian, and floats as their bits, so every value comes back exactly.
  - **The payload is sections, each a four-letter tag, a length and a body**: `TICK` (the server's tick), `PLYR` (a count and a 63-byte record per player: id, faction, arrival point, and the Frigate) and `DRON` (a count and a 38-byte record per drone). A ship is its position, velocity, facing, speed, turn timer, hull and shield in points, whether it is destroyed, and its respawn countdown. **A later step adds a section of its own** (`BELT`, `MINE`, …) and raises the version. There is no migration: an older file is refused (§0, 14).
  - **`DecodeWorld` treats the file as untrusted.** It refuses, with a sentence naming why: fewer than 16 bytes, a wrong magic, another version, a payload length that does not match the file, a checksum that does not match, a section missing, out of order, running past the end or longer than its body, a record count larger than the bytes left could hold (checked before anything is resized), a float that is not finite, a facing outside 1 to 16, a negative hull or shield, and a nil or repeated player id. `MAX_WORLD_FILE_BYTES` (64 MiB) bounds what is read at all.
- **What is not kept**, beyond §2's shots, effects and sensor state: **entity ids** (a restored ship gets a new one), **a laser's cooldown** (a restored gun is ready), and **a drone's order**. A drone is matched to its route by the order the server added it in, and a restored drone resumes its patrol from the point of its route nearest to where it is (`NearestPatrolPoint`, which `ChooseOrder` now uses too). A drone that was destroyed comes back on its countdown, at its route's start, as a destroyed drone always has.

### Checkpoints

- **`Game::Checkpointer`** (`GameLogic/Checkpointer.h`). **`CHECKPOINT_TICKS` (300, 5 s) lives in `Checkpointer.h`**, beside the one thing that reads it, not in `CombatTuning.h`, which holds combat's tuning.
  - **On the tick thread**, after `server.Tick()`, `Tick(serverTick, capture)` checkpoints on every multiple of the interval: `capture` builds a `WorldRecord` from the server (`FlightServer::Capture()`), which is moved to the worker under a mutex. That is everything the tick pays for, and it is what `tickThreadNs` times.
  - **One worker thread** (`std::jthread`) encodes the record and saves it through the store. Each is timed (`encodeNs`, `saveNs`, together `workerNs`).
  - **If the previous write is still running, the checkpoint is skipped and counted**, without even capturing, never queued. A disk that cannot keep up loses checkpoints, not ticks.
  - **No exception leaves the worker.** A save that fails or throws is counted in `failed` and its message kept (`LastError`); the worker carries on.
  - **`Flush(world)`** waits for the worker and then encodes and saves on the calling thread: the clean exit's last checkpoint. The destructor lets the worker finish what it was handed and writes nothing new.
- **`FlightServer::Capture()`** gives the tick, every player who has said `Hello` since the server started (connected or not, ordered by id) and every drone in the order it was added. **`FlightServer::Restore(world)`** takes it up on a server that has its drones and no connection yet: the tick goes on from the saved one, every saved player is known and absent until their `Hello`, and the drones are as they were.

### The player: a profile id and `Hello`

- **`Game::PlayerId`** (`GameCommon/PlayerId.h`): 16 bytes, all zero being the nil id (`NO_PLAYER`), compared bytewise, printed as 32 lower-case hex digits. It replaces the 32-bit alias in `Combat.h`: a `Combatant` now carries the real id.
- **`Profile.dat`** (`GameApp/Profile.h`): 28 bytes, the magic `IOPF`, `PROFILE_FORMAT_VERSION` (1), the id and a CRC-32. `LoadOrCreateProfile(path, randomBytes, …)` reads it if it is there and writes a new one through `WriteFileDurably` if it is not. A file that is there and cannot be used (unreadable, wrong size, magic, version or checksum, a nil id) fails with a message naming it, and is never overwritten. `Main.cpp` fills the random bytes with `BCryptGenRandom(nullptr, …, BCRYPT_USE_SYSTEM_PREFERRED_RNG)`, which needs **`bcrypt.lib`** linked into the executable.
- **`Hello{protocolVersion, playerId}`** (`FlightProtocol.h`, kind 3, 21 bytes) is the client's first message. **`FLIGHT_PROTOCOL_VERSION`** is new, at 1; each later step that changes a record raises it (§7).
- **The server keeps a new connection pending until its `Hello`.** It has no ship and is sent nothing. Anything else first, a `Hello` of another protocol version, a nil id or an id already connected closes it, and so does a second `Hello` (which does not decode as a command). **The id's format is the only thing the server trusts in it**: it is not a secret, and the server takes it as the client's claim of who they are, as §0, 13 settles for this MVP.
- **`Connect(transport, arrivalWorld, faction)` keeps its signature** and its arguments now mean "for a new player": the `Hello` decides. An id the server has never seen gets a Frigate of that faction at that point, kept with the player from then on. An id it knows takes up what it left: its own faction and arrival point, its Frigate where it was, arriving there with the FTL effect, or its countdown if it was destroyed. **A player's ship arrives in the tick that reads their `Hello`**, not at `Connect` as before.
- **A player who disconnects** is turned into a record and kept by id; their ship leaves the sector. The record is in the next checkpoint. **A destroyed player's countdown stops while they are away**: they come back with what was left of it, at most `RESPAWN_TICKS`.
- **`--measure`'s sessions each send a `Hello`** with an id derived from their pilot seed (`SimulatedSession::SessionPlayerId`: two SplitMix64 outputs of the seed on a stream of its own, never nil), so a run is still seeded end to end.

### The game's files

`Main.cpp` keeps both files in **`%LOCALAPPDATA%\InterstellarOutpost\`** (`SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_CREATE)`, the folder made if missing). **On start, before the window**: the folder, the random bytes, `Profile.dat` (read or made), then `World.dat` (read if there). A failure at any of these stops the game with a message box. For a save it cannot use, the box names the full path, says it has been left as it is, and says that deleting it starts fresh. **Then** the window, the device and the server as before; the drones are added and, if there was a world, `server.Restore`; the client connects and sends its `Hello` before anything else. **While running**, `checkpointer.Tick` follows every `server.Tick()`. **On a clean exit** (the window closed), `Flush(server.Capture())`; a failure there is a message box naming the file. *(Since the merge with step 2, on every exit after the server has started; see below.)*

## Measurements

### The file store under `--measure`

**Linux container, g++ 13.3 `-O2 -DNDEBUG`, a 4-core Intel Xeon at 2.10 GHz, `World.dat` on ext4 on a virtual disk (`/dev/vda`), loopback transport, 60 simulated seconds a run (600 ticks of warm-up, then 3,600 measured ticks), unpaced. Not the owner's machine and not NTFS; the owner's Release figures replace these.** `MeasureRun.cpp` was built with the portable sources against a throwaway `main` kept outside the repository, with the QUIC transport stubbed out (the loopback never touches it), as ADR-016 does. `--measure` now checkpoints through a `FileWorldStore` in a fresh folder under the system's temporary folder, deleted when the run ends; `checkpointer.Tick` runs after each measured tick, outside the tick's timing. Each cell is the median of three runs; `uptime` before the three batches gave load averages of 3.92, 5.50, 3.34; 2.37, 4.87, 3.23; and 2.45, 4.45, 3.17 (1, 5 and 15 minutes).

**A run checkpoints 12 times (3,600 / 300), so a "p99" here is the largest of 12.** Read the p50s and the bytes as the figures; the p99s say only that nothing was far off.

| Sessions | Layout | Tick p50 / p99 µs | Checkpoint on the tick thread p50 / p99 µs | Encode p50 ms | Write + flush + rename p50 / p99 ms | Bytes a checkpoint | Skipped (of 12) |
|---:|---|---:|---:|---:|---:|---:|---:|
| 1 | clustered | 2.6 / 5.7 | 1.6 / 2.9 | 0.006 | 0.79 / 1.49 | 267 | 4 (runs: 0, 4, 6) |
| 1 | spread | 2.3 / 4.9 | 0.9 / 1.8 | 0.005 | 0.63 / 0.86 | 267 | 0 (runs: 0, 0, 7) |
| 100 | clustered | 144.6 / 695.2 | 14.1 / 18.3 | 0.047 | 1.36 / 3.22 | 6,504 | 0 |
| 100 | spread | 119.4 / 502.1 | 16.8 / 62.8 | 0.043 | 1.39 / 3.34 | 6,504 | 0 |
| 400 | clustered | 1,128.8 / 8,140.3 | 57.5 / 81.0 | 0.136 | 1.70 / 4.56 | 25,404 | 0 |
| 400 | spread | 1,248.6 / 7,652.4 | 66.9 / 87.5 | 0.138 | 1.92 / 5.06 | 25,404 | 0 |

- **Bytes are exact and follow the layout**: 16 bytes of header and checksum, 12 for `TICK`, 12 + 63 per player for `PLYR`, 12 + 38 per drone for `DRON` (four drones). 267 at one player, 25,404 at 400 (16 + 12 + 25,212 + 164).
- **On the tick thread the checkpoint costs about 0.06 ms at 400 players**, once every 300 ticks: about 5 % of a single 400-session tick's p50, and 0.02 % of the ticks' time spread over the interval. It is the capture, a copy of the server's ships into records; the hand-off is a move.
- **On the worker, the write is the cost and the encoding is not**: 0.14 ms to encode 25 KB, 1.7 to 1.9 ms to write, flush and rename it. Writing 267 bytes still costs 0.6 to 0.8 ms: the two flushes are most of it.
- **The skips at one session are the unpaced loop's, not the disk's.** A one-session tick is about 2.5 µs, so 300 ticks pass in under a millisecond of wall time, less than one write. In the game, 300 ticks are 5 s. At 100 and 400 sessions 300 ticks take longer than a write, and nothing was skipped.
- **The tick figures are ADR-016's columns, measured again** on this tree with `Hello` and the checkpoints; the snapshot bytes per session per second (1,780; 50,691; 37,476; 181,593; 200,753 for the cells above) were identical in all three runs of each cell. At 25 clustered, measured while building this, they are 15,133, which is ADR-016's figure: `Hello` and the checkpoints changed nothing the server sends.

### How the write grows with the file

The same container, a throwaway program calling `WriteFileDurably` 15 times per size and taking the median, three runs, at a load average of about 9.7 while other work shared the machine: **about 4 ms from 25 KB to 1 MB, 11 to 15 ms at 10 MB, 65 to 68 ms at 64 MiB.** Up to a megabyte the flushes are the cost, not the bytes. (The 25 KB figure is about twice the `--measure` one above, taken at half the load: these figures are this container's, and only their shape carries over.)

### ESE and winsqlite3: not measured

**Neither was measured.** Both are Windows DLLs and this step was built in a Linux container, with no Windows machine to run them on; a figure for them would have been an estimate, which this repository does not quote (AGENTS.md §6). They are compared below from Microsoft's documentation. Measuring them would take a Windows build of a store of each kind and the same `--measure` run; that is the work to do if the file store's figures on the owner's machine say it is needed.

| | Plain file (chosen) | ESE (`esent.h`, `esent.lib`) | winsqlite3 (`winsqlite/winsqlite3.h`, `winsqlite3.lib`) |
|---|---|---|---|
| **API shape** | Four calls of the file API and our own encoder; a `std::span` of bytes in and out. | A C API of instances, sessions, databases, tables and cursors: `JetCreateInstance`, `JetInit`, `JetBeginSession`, `JetAttachDatabase`, `JetOpenTable`, then `JetPrepareUpdate`/`JetSetColumn`/`JetUpdate` inside `JetBeginTransaction`/`JetCommitTransaction`, and `JetTerm` on exit. | SQLite's C API: `sqlite3_open_v2`, prepared statements, `BEGIN`/`COMMIT`. Documented on Learn as one of the "Extension APIs for Windows 10 devices", pointing to sqlite.org for the API itself. |
| **Crash recovery** | A whole new file or the whole old one, by the atomic rename; the checksum refuses anything else. A crash loses what happened since the last checkpoint. | Write-ahead transaction logs replayed by `JetInit` after a crash ("ARIES style recovery", per `JET_paramRecovery`), to a transaction-consistent database. Corruption surfaces as `JetInit` errors such as `JET_errLogFileCorrupt` or `JET_errCheckpointCorrupt`. | A rollback journal or a write-ahead log, rolled back or replayed when the database is next opened. |
| **Schema** | The layout in `WorldRecord.cpp`; a change is a new section and a new version. | Tables, columns and indexes created through the API (`JetCreateTableColumnIndex` and kin); a change to them is code the game runs at start. | SQL tables (`CREATE TABLE`); a change is SQL the game runs at start. |
| **What sits on disk** | `World.dat`, and `World.dat.tmp` during a write. | The database file, a checkpoint file (`edb.chk`), transaction logs (`edb*.log`) and reserved logs, in folders set by `JET_paramSystemPath` and `JET_paramLogFilePath`. The logs are, in its documentation's words, "just as important (if not more so) than the database files" and must not be deleted by hand; without circular logging (`JET_paramCircularLog`) they accumulate until a backup. | The database file and, while it is open or after a crash, its `-journal` or `-wal` and `-shm` files beside it. |
| **Who owns the DLL's version** | Nobody: no DLL. | Windows: `esent.dll` is a system component, serviced by Windows Update. | Windows: `winsqlite3.dll` is a system component. The SDK's header moves with it (the SDK release notes for build 10.0.28000.3231 record an update of `winsqlite3.h` from SQLite 3.51.1 to 3.53.4), and the DLL a player's machine loads is whichever its Windows has. |
| **Testable on Linux** | Yes: the same code, `fsync` for `FlushFileBuffers`. | No. | Not the Windows DLL; SQLite itself is, but that is not what would ship. |
| **What a checkpoint writes** | Everything, every time. | Only the records that changed, as log records and then pages. | Only the pages that changed. |

**Decision: the plain file.** At this MVP's scale the whole world is 25 KB at 400 players and is written in under 2 ms on the worker, in a 5-second interval, while the tick pays 0.06 ms for the copy. Neither engine's strength, writing only what changed, has anything to save at that size, and each would bring a schema, a log directory or journal files the player can damage by tidying a folder, a DLL version that Windows Update moves under us, and code that cannot run in the Linux tests. The file is one thing to name in the refusal message and one thing to delete for a fresh world (§0, 14). `WorldStore` stays, so a second engine is a second implementation behind it.

**When ESE would earn its place.** When rewriting everything stops being cheap against the interval, or when a change must be durable on its own rather than with the next checkpoint:

- **Size.** Rewriting is linear in the file. The measured write is about 4 ms up to a megabyte and 65 ms at 64 MiB here. A record is 63 bytes a player, so a megabyte is over 16,000 players' Frigates; the rocks, Miners and stockpile of later steps add to every player and sector, and a server with many sectors adds again. Somewhere between tens and hundreds of megabytes, which is a server holding many sectors and their players rather than this one, the full rewrite takes a noticeable share of the 5 s and a write per checkpoint of every unchanged byte, and ESE's incremental writes are worth their cost. That is when to measure it on Windows, not before.
- **Transactions that must not be lost.** A trade between players, or a purchase, that must not roll back by up to 5 s on a crash needs its own durable commit. ESE gives that per transaction. The file store cannot without becoming a log.
- **ESE over winsqlite3** for that server: ESE is the documented engine for Windows applications and services, with its recovery and its files under the game's control through system parameters; winsqlite3's version is not the game's to choose, and SQL buys this game nothing its own records do not.

## Tests

47 new tests: `ChecksumTests` (2) and `DurableFileTests` (5: round trip, replace, a leftover `.tmp` ignored and replaced, a missing and an oversized file, a folder that is not there) in `NeuronCoreTests`; `PlayerIdTests` (4) and a `Hello` test in `FlightProtocolTests` in `GameCommonTests`; `WorldRecordTests` (10, one per failure the decoder lists and the round trip of every field), `WorldStoreTests` (3), `CheckpointerTests` (6, including the skip, a store that throws and a destructor that does not drop a handed-over record) and 10 in `FlightServerTests` (the pending connection, each way `Hello` is refused, a returning player, `Capture`/`Restore` of players and drones, and **a restored server sending a returning player the same snapshot**, entity ids aside) in `GameLogicTests`; `ProfileTests` (4), and one each in `FlightClientTests` and `SimulatedSessionTests`, in `GameAppTests`. 364 tests pass on Linux with g++, clang++, and g++ with AddressSanitizer and UndefinedBehaviorSanitizer, through a shim of the unit-test framework.

Existing tests changed only where they had to: `CombatTests` and `LaserShotsTests` build a `Combatant` with a 128-bit id (a `Player(n)` helper) instead of the integer; `FlightProtocolTests` expects kind 3 to be `Hello` and 4 to be unknown; `FlightServerTests`' test pilot sends a `Hello`, and two assertions on the ship count before and after a tick move by one tick, because a ship now arrives when its `Hello` is read.

## What this forecloses

- **Every checkpoint rewrites the whole world.** Fine at this size (above); the decision to revisit at the scale above.
- **A crash loses up to 5 s.** As first built, so did any exit that was not the window closing; since the merge with step 2 every exit after the server has started writes the last checkpoint (below).
- **No migration.** A file of another version is refused and the player deletes it (§0, 14). Each step that adds a section raises `WORLD_FORMAT_VERSION`, so every save made before that step stops loading after it. That holds from the first save that ships; the belt's section came in at version 1 (below).
- **The id is a claim, not a proof.** Anyone who knows a player's id can be that player. That is §0, 13's local profile, and accounts are the decision that changes it.
- **`--measure`'s CSV has seven new columns** (`checkpoint_tick_p50_us`, `checkpoint_tick_p99_us`, `checkpoint_encode_p50_ms`, `checkpoint_write_p50_ms`, `checkpoint_write_p99_ms`, `checkpoint_bytes`, `checkpoints_skipped`). An older `measure.csv` beside the executable keeps its old header; delete it before comparing.
- **A drone's order, a gun's cooldown and entity ids are not kept**, so a restart is visible to a sharp eye: a drone turns to its nearest patrol point, and every ship has a new id.

## The merge with step 2 — 2026-12-13

Step 2 ([ADR-023](ADR-023-asteroid-belt.md)) was built beside this one and merged onto it. What the merge changed here:

- **`World.dat` gains a `BELT` section**, after `DRON`: ADR-023's `EncodeBelt` bytes (the generator's state, the next rock id, the next refill tick, a count, and 21 bytes a rock), read back with `DecodeBelt`. The section is 8 + 20 + 21 a rock bytes, which `WorldRecordTests::TheLayoutIsTheOneTheHeaderDescribes` holds: 343 bytes with the belt's 15 start rocks, 448 at its most, 20. The measurements above were taken before the merge, without it; they were not run again.
- **The belt is read as untrusted, like the rest.** `DecodeBelt` already refused a size out of range, ore that is out of range or does not match the size, ids out of order or past the next one, and a count the bytes left cannot hold, before allocating. It now also refuses an entry point that is not finite, as `ReadFinite` does for every other float. `DecodeWorld` also refuses a rock that enters after the world's tick.
- **`WORLD_FORMAT_VERSION` stays 1.** No `World.dat` has shipped: step 1 was never released without step 2. A file written by a build of step 1 alone has no `BELT` section and is refused, naming the section ("the world ends where its BELT section should start"); deleting it starts fresh, as §0, 14 settles.
- **`Capture()` includes the belt and `Restore()` restores it.** The tick is kept and restored too, so the rocks' entry ticks and the next refill tick are on the restored server's clock and need no rebasing. `FlightServerTests::ARestoredBeltGoesOnAsTheOriginalWouldOnTheSameTicks` saves a server's world past a refill and a mined rock, through `EncodeWorld` and `DecodeWorld`, restores it into a second server, and ticks the two side by side for 2,500 ticks through two more refills and rocks drifting out: every tick, the same rocks, bit for bit in the same places, and the same next refill tick.
- **After a restore every player is sent the whole belt again**: `Restore` clears each connected player's "belt sent" flag and their pending belt records. A connection waiting for its `Hello` is sent nothing, as before, and its first snapshot after the `Hello` carries the whole belt. One test for each.
- **Every exit writes the last checkpoint.** `Main.cpp` sends every exit after the server has started through one function, `finish`: the window closing, a failed connection to the server, a failed resize, a failed frame and a dropped connection. It flushes `Capture()` and then shows the error, if there was one, with a failed save added to it. Those failures are the client's, so the server's world is intact when it is written. A crash or a kill still loses up to 5 s.
- **`bcrypt.lib`**, which `BCryptGenRandom` needs, is linked into the executable in both configurations. Step 1 as first committed named it here but did not add it to the project; it went in when step 1 was put onto step 2.
- **Verified** on Linux after the merge: `410 tests, 0 failed` with g++, with clang++, and with g++ under AddressSanitizer and UndefinedBehaviorSanitizer; clang-tidy clean over the changed files; `Main.cpp`, `MeasureRun.cpp` and `FlightScene.cpp` pass a MinGW syntax check. Not built with MSVC and not run on Windows.

## Left open

- **The owner's figures.** NTFS, `FlushFileBuffers` and the owner's disk will give other write times; the Release `--measure` run on Windows replaces this table.
- **What a player's absence means for the world** beyond keeping their ship: a ship that sits out a disconnect is not in the sector at all, so it cannot be attacked while its owner is away. Whether that should change is a design question for when Miners keep working without their owner.

## Verification

Built and tested on Linux as above; `Build/CheckFormat.py` and `Build/CheckProjectFiles.py` are clean, and clang-tidy finds nothing new in the changed files. `Main.cpp`, `MeasureRun.cpp`, `DurableFile.cpp`, `Profile.cpp` and `Checkpointer.cpp` pass a MinGW syntax check against its Windows SDK headers. **Nothing here has been run on Windows**: the `CreateFileW`/`MoveFileExW` branch of `WriteFileDurably`, `BCryptGenRandom`, the save folder, the message boxes, `--quic-check`, and the MSVC build are for CI and the owner's machine.
