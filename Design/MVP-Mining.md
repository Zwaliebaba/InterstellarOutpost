# MVP 4 — Mine a belt, and keep it

**Status: drafted 2026-12-13 from the owner's answers (§0). The build is planned in five steps (§9), each merged on its own. Step 1 is built: identity and the universe store ([ADR-022](ADR/ADR-022-universe-store.md)). Step 2 is built: the belt ([ADR-023](ADR/ADR-023-asteroid-belt.md)). The two are merged: the universe store keeps the belt. Step 3 is built: the Miners, their orders and the stockpile ([ADR-024](ADR/ADR-024-miners-and-mining.md)). Step 4 is built: the mouse, selection and `OrderRequest` ([ADR-029](ADR/ADR-029-mouse-selection-and-orders.md)). Step 5 is built: the HUD's ore readout, Miners panel and minimap additions ([ADR-030](ADR/ADR-030-hud-mining.md)). The owner's four answers after steps 4 and 5 are built ([ADR-031](ADR/ADR-031-miner-visibility-and-ramming.md), §0 items 16 to 19). The server's tick at 400 sessions with the Miners is profiled and fixed ([ADR-032](ADR/ADR-032-server-tick-with-miners.md)).**

The fourth playable build, and the first slice of the outpost game `Design.md` settles as the core of play. The first three MVPs built the pilot's half: flying, fighting, and a server that carries a crowd. This one builds the first piece of the other half. **An asteroid belt drifts past the field. The player orders two Miners to it with the mouse. They cut ore, haul it to the Starbase and add it to a stockpile the HUD shows. The drones can kill them on the way.** And from this build on, **the universe is kept**: the stockpile, the ships, the drones and the rocks are as they were when the game last closed.

Nothing here is torn out by what comes after it:

- **Miners are flown by orders**, through ADR-011's `OrderPilot` and the same `FlightServer::Fly` as every ship. Fleets of other classes are more orders on more ships, not a second mechanism.
- **The universe store sits behind an interface** the server owns. When the server leaves the process, the store leaves with it.
- **A player is identified by a profile id that the client sends**, not by the connection. When accounts arrive, they issue that id instead of the machine making it.

The markers are those of [`MVP-Flight.md`](MVP-Flight.md): **settled** parts carry the owner's date. **Proposed** parts are Claude's engineering design, and each becomes an ADR in the commit that builds it (AGENTS.md §6). Everything in [`MVP-Combat.md`](MVP-Combat.md) and [`MVP-Network.md`](MVP-Network.md) that this file does not replace still holds.

---

## 0. Owner's decisions — *settled 2026-12-13*

1. **MVP 4 is mining and persistence together**, in one MVP.
2. **One resource: ore.** The resource list stays open in `Design.md` §2.
3. **The stockpile is a number** that rises as ore is delivered. Spending it is a later slice.
4. **Miners are ordered, not flown.** The player keeps flying the Frigate and orders **two Miners**.
5. **Orders are given with the mouse**: select a Miner, right-click a rock to mine it.
6. **Ore is delivered to the Starbase.** The stockpile rises on delivery, not as ore is cut. The mining rig stays scenery.
7. **The belt sits near the Starbase, outside its safe zone**: a short haul across open PvP space, near one drone route, so escorting matters.
8. **Rocks shrink as they are mined** (Large → Medium → Small → gone), and **the belt refills**: new rocks drift in at its edge at a slow, tunable rate.
9. **Miners can be destroyed.** The drones attack them like any ship of another faction. A destroyed Miner loses its cargo and is replaced at the Starbase after a delay.
10. **Everything persists**: the player's state (the stockpile, the Frigate, the Miners and their cargo) and the universe's (the rocks and what is mined out of them, the drones).
11. **A crash may lose a few seconds.** The server checkpoints on a timer and on a clean exit.
12. **The storage engine is Claude's to decide, by ADR**, comparing ESE, winsqlite3 and plain files the server writes itself. All three come with Windows, so R14 stays closed.
13. **A player is a local profile**: an id made on first run and kept on this machine. No login, no password.
14. **A fresh universe is made by deleting the save files.** There is no flag and no migration. A save the game cannot read is refused with a message that names the file, never overwritten.
15. **Built now, in parallel with the owner's Windows checks of MVP 3.** Nothing here waits for the bandwidth or sector decisions.
16. **A docked Miner is sensed only by its owner** (2026-12-13, after the step 3 measurement). Every player's Miners dock at the same berths, so sending them to everyone multiplied the tick and the bytes by three or four at 400 sessions. A Miner appears to others once it undocks and leaves their view when it docks ([ADR-031](ADR/ADR-031-miner-visibility-and-ramming.md)). *The bytes were the sending; most of the tick was the server's rams and sensors working through the docked Miners, which [ADR-032](ADR/ADR-032-server-tick-with-miners.md) removed without a change of behavior.*
17. **Miners of different players do not ram each other** (2026-12-13). They pass through each other and take no damage from each other. Drones and Frigates still ram and damage Miners.
18. **The minimap shows the whole belt** (2026-12-13), every rock, whether or not a ship of the player's senses it, as it does now. No code changes.
19. **A refused order stays silent** (2026-12-13): no message to the player, and the order marker still shows. A Debug build logs the server's `DroppedOrders` count once a minute when it changed; a Release build logs nothing.
20. **Many Miners at one belt is not a case to support** (2026-12-13, after [ADR-032](ADR/ADR-032-server-tick-with-miners.md)'s measurement). Players will get **their own station and an area around it**, and **each player's area gets its own asteroids** (`Design.md`, *Claims* and *Asteroids*), so 400 players' Miners will not work one belt. The MVP keeps its one belt by the one Starbase, and its supply is not changed; belts per claim come with claims. `--measure mining` at 400 sessions is a stress case, not a target.
21. **Mining traffic is not cut now** (2026-12-13). Every player is still sent every Miner working in their sensor range; the cost stays measured (ADR-032) and is revisited when the server leaves the process.
22. **The HUD's ore icon stays as converted** (2026-12-13), with two of the four hull greys (`#929292`, `#454545`), as `Vga.lua` converts the asteroids. The faction recolour never touches HUD art.

---

## 1. Scope — *proposed*

| | |
|---|---|
| Player | The Frigate as in MVP 3, flown with the keyboard. **The mouse selects and orders.** |
| Miners | **Two Miners** (`Spaceship-Miner`), the player's, in Navy. They start docked at the Starbase and do nothing until ordered. |
| Belt | One belt of **10–20 rocks** (`Art/Environment/Asteroid-*`) drifting slowly past the field's north-east, outside the safe zone, within reach of drone route B. |
| Mining | A Miner ordered to a rock flies to it, cuts ore with `Effect-MiningSpark` at its cutter head, and when full hauls it to the Starbase. Then it goes back to the same rock, or the nearest one if that rock is gone. |
| Stockpile | One number per player, raised on delivery, shown in the HUD's top bar. |
| Danger | The drones attack Miners as they attack the Frigate. A destroyed Miner drops its cargo and comes back docked after `MINER_RESPAWN_TICKS`. It keeps its order. |
| Persistence | The server keeps the universe in a store, checkpointed every `CHECKPOINT_TICKS` and on a clean exit, and loads it on start. |
| HUD | The ore stockpile, and a small Miners panel: each Miner's state and cargo, clickable to select it. |

**Out:**

- spending ore, and any second resource;
- accounts, login, and the server in its own process;
- orders for the Frigate, or for any ship but a Miner;
- path-finding (§4 keeps the haul line clear instead);
- box selection, control groups and keyboard shortcuts for orders;
- how sensor groups form (`Design.md` §2). A player's own Miners count as their own sensors, which `Design.md` §1 already settles;
- the mining rig as a delivery point, and refining;
- migrating saves between formats (§0, 14).

---

## 2. Identity and the universe store — *built; [ADR-022](ADR/ADR-022-universe-store.md)*

**The profile.** On first run the client makes a 128-bit random **player id** (`BCryptGenRandom`, the system's preferred generator) and writes it to `%LOCALAPPDATA%\InterstellarOutpost\Profile.dat`, with a magic, a format version and a checksum (`GameApp/Profile.h`). It sends the id in a new **`Hello`** message, the first one on the connection, with the protocol's version. The server keys every player's state by that id, not by the connection. A connection that sends anything before `Hello`, or sends it twice, is closed, and so is one whose `Hello` has another protocol version, the nil id or the id of a player already connected. The measurement run's simulated sessions each make an id of their own from their seed.

**The universe.** The server holds the universe in one in-memory model, as it does today, and a **`UniverseStore`** (`GameLogic`) writes and reads it. Two implementations sit behind it: `FileUniverseStore`, the engine §2.1 chose, and `MemoryUniverseStore` for tests. The server turns its model into a `UniverseRecord` (`FlightServer::Capture`) and takes one up on start (`FlightServer::Restore`); `UniverseRecord.h` encodes it as `Universe.dat`. What is stored:

| Whose | What | Built in |
|---|---|---|
| Each player, by id | Their faction and arrival point. The Frigate: position, velocity, facing, speed, turn timer, hull, shield, and whether it is waiting to respawn and for how long. | Step 1 |
| | The ore stockpile. Each Miner: the same as the Frigate, plus its cargo, its order and the rock that order names. | Step 3 |
| The universe | The server's tick. Each drone: the same fields as the Frigate. **Not its order**: a restored drone resumes its patrol at the point of its route nearest to it. | Step 1 |
| | Each rock: id, size, ore left, where and when it entered the belt. The belt's next refill tick and its random number generator's state. | Step 2, in the `BELT` section since the merge of steps 1 and 2 |

Shots in flight, effects, sensor state, entity ids and lasers' cooldowns are not stored. They are gone after a restart, and nobody would notice. Each later step stores what it adds as a section of its own in `Universe.dat`. Its format version stays 1 until a save has shipped: the belt's section came in at 1, because no `Universe.dat` had been released without it.

**When.** The server checkpoints every **`CHECKPOINT_TICKS` (300, 5 s, in `GameLogic/Checkpointer.h`)** and on every exit once the server has started, clean or not: the window closing, and a failed resize, a failed frame or a dropped connection, which are the client's failures and leave the server's universe intact. A checkpoint copies the model on the tick thread, which is the part the tick pays for, and ADR-022 measures it. A worker thread then encodes and writes the copy, so a slow disk never stalls a tick. If the previous write has not finished, the next one is skipped and counted, not queued. A player who disconnects is written at the next checkpoint. Their ships leave the sector on disconnect and return where they were on reconnect, with the FTL arrival; a destroyed player's countdown waits while they are away.

**Durability.** A checkpoint replaces the previous one atomically: written to `Universe.dat.tmp`, flushed, and renamed over `Universe.dat` with `MoveFileExW(MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)` (§2.1). Killed mid-write, the game comes back with the last complete checkpoint, never with half of one.

**A save the game cannot read** has a format version it doesn't know, fails its checksum, or doesn't parse. It stops the game before the first frame with a message that names the file's full path and says that deleting it starts fresh (§0, 14). Nothing is overwritten. The same holds for `Profile.dat`.

### 2.1 The engine — *decided: plain files; [ADR-022](ADR/ADR-022-universe-store.md)*

ADR-022 compared the three candidates. **The server writes one versioned binary file itself**, rewritten whole at every checkpoint. On Windows it is written to a temporary name with `CreateFileW` and `WriteFile`, flushed with `FlushFileBuffers` and swapped in with `MoveFileExW`, not the `ReplaceFileW` this section first named: `ReplaceFileW` cannot write through, needs an existing file to replace, and has failure modes that leave the two files half-swapped. Elsewhere `fsync` and `rename` do the same, so the tests run the same code on Linux.

- **Measured**, on Linux in a container (ADR-022's table): at 400 players a checkpoint is 25,404 bytes; it costs 0.06 ms on the tick thread, 0.14 ms to encode and about 2 ms to write and flush on the worker. The owner's Windows figures replace these.
- **ESE and winsqlite3 were not measured**: both are Windows DLLs and the step was built without a Windows machine. ADR-022 compares them from their documentation (API, crash recovery, schema, files on disk, who owns the DLL's version).
- **ESE would earn its place** when the universe is too large to rewrite every 5 s (a server holding many sectors, tens to hundreds of megabytes), or when a change must be durable on its own rather than with the next checkpoint. `UniverseStore`'s interface stays the same either way, and the tests run against the in-memory store on every platform.

---

## 3. The belt — *built; [ADR-023](ADR/ADR-023-asteroid-belt.md)*

**Built as ADR-023 describes.** The band runs from (34, −3), drifting along +x: x 34–58, y −6 to 0, its middle 25.2 tiles from the Starbase's deck, its near edge 3 tiles beyond route B. The rock radii measured from the art are 1.26, 0.86 and 0.40 tiles. A shot stops on a rock, which takes no damage (`ShotEndReason::Rock`); this section did not say. A rock that enters Medium or Small holds that size's most ore (199 or 99). The belt is kept in a `BeltState` with its own encoding, which the universe store writes as its `BELT` section; a restored server's rocks are where the original's would be, and it refills on the same schedule (ADR-022's and ADR-023's notes on the merge). What follows is the plan as it was written; where the build differs, the ADR says so.

**Rocks belong to the sector, like stations.** Every player is sent every rock, without sensor filtering, because `Design.md` §1 gives a player the whole sector's map. A rock has an **id**, a **size** (Large, Medium or Small), **ore left**, and an **entry**: the tick it entered the belt and the point where it did. **Its position at any tick is a function of its entry**: it moves along the belt's axis at `BELT_DRIFT_TILES_PER_SECOND` (0.1, a tile every 10 s, as `Design.md` settles). Client and server compute it with the same `GameCommon` function, so a drifting rock costs no bytes per snapshot. The client is sent a rock when it enters, when it changes size, and when it is gone, plus the whole belt when the player connects.

**Blocking.** A rock blocks ships like a footprint, with a **collision circle** sized to its art (`ROCK_RADIUS_TILES` per size, measured from the sprites when they are baked). The client's prediction (ADR-013) blocks against rocks as the server does, from the same function. A rock drifting into a ship **pushes it** along the rock's motion, without damage. A ship can't push a rock. The step's ADR settles how a circle sweeps against the square ships and the station footprints.

**The belt's shape.** A straight band, **`BELT_LENGTH_TILES` (24) long and `BELT_WIDTH_TILES` (6) wide**. Rocks enter at its upstream end at random places across its width and leave at the downstream end. It sits outside the Starbase's safe zone, about 25 tiles from the deck, where route B's drones (x 35–45, y 3–8) can reach it. The coordinates are placed in step 2, with two tests:

- the straight line from every point of the belt to the Starbase's dock point keeps clear of every footprint (§4, the haul);
- the belt keeps clear of every footprint and of the safe zone.

**Refill.** At the start the belt holds `BELT_START_ROCKS` (15), spread along its length, from a seeded generator. Whenever it holds fewer than `BELT_MAX_ROCKS` (20), a new rock enters every `BELT_REFILL_TICKS` (1200, 20 s). A rock that leaves the downstream end is gone, mined or not, so the belt neither grows forever nor stands still. The generator's seed and state are stored (§2), so a restart doesn't replay the same rocks.

**Ore and size.** A Large rock holds `ROCK_ORE_LARGE` (300) and enters Large, Medium or Small at random. It becomes Medium below 200 ore left, Small below 100, and is gone at 0. Each change of size is sent, and drawn with a puff of `Effect-MiningSpark`. All the numbers live in `GameCommon/MiningTuning.h` and are tuned by feel.

---

## 4. Miners and their orders — *built; [ADR-024](ADR/ADR-024-miners-and-mining.md)*

**The ship.** `ShipClass` gains **`Miner`**, drawn with `Spaceship-Miner` at its facings (64 since 2026-12-13, ADR-028) with its engine animation, in its owner's faction ramp. Its numbers: `MINER_HULL` (60), `MINER_SHIELD` (20), the Frigate's flight model, a collision square of `SHIP_HALF_EXTENT_TILES` (it is 1×, `Design.md` §1), the small shield, explosion and arrival, and no gun. Each player owns `MINERS_PER_PLAYER` (two), made when the server first sees their id, docked at the Starbase.

**Ownership.** A ship's owner is the player id its `Combatant` already carries for the Frigate (step 1); drones have none. Orders are accepted only from the ship's owner (`FlightServer::OrderMiner`; the wire comes in §5). A player's Miners are their own sensors, alongside the Frigate, docked or not. A docked Miner is sent to its owner alone (§0, 16). Ships of one player never damage or ram each other, so a player's Miners and Frigate pass through one another, and so do two players' Miners (§0, 17).

**Two new orders** join ADR-011's `Order`, flown by `MinerWork` (`GameLogic/Mining.h`) with `OrderPilot`'s steering. A Miner is always in one of four phases: `Docked`, `ToRock`, `Mining`, `Hauling`.

- **`MineOrder{rock}`.** Fly until the rock's edge is within `MINING_RANGE_TILES` (1.5), aiming to stop 0.75 from it, and face it. Cut `MINING_ORE_PER_SECOND` (10), one ore every 6 ticks, into the hold until it holds `MINER_CAPACITY` (100) or the rock is gone. Then fly to its berth at the **dock** and unload: the hold is added to the owner's stockpile at once. Then go back to the rock, or, if it is gone, to the rock nearest the dock. If the belt is empty, wait docked until a rock enters. A rock that goes while the Miner is on its way turns it to the rock nearest it. A Miner cutting holds still; a rock that drifts out of range is closed on again. The Miner shows `Mine_Loop` at its `Gun_D<n>` point while cutting, and `SensedShip` gains a `mining` flag for it.
- **`DockOrder`.** Fly to the berth from anywhere in the cycle, unload whatever is in the hold, and wait there. A new `MineOrder` sends it out again.

**Flying there.** Both orders use `MoveTo`'s steering, which doesn't path-find (ADR-011). §3's tests, and one for each berth, keep the haul line clear of stations. A rock drifting across the line pushes a Miner aside and it carries on. A Miner can still stall against a rock on its way out, so a Miner that hasn't moved `STALL_TILES` (0.5) in `STALL_TICKS` (180) picks the rock nearest it after the one it was flying to. That is the whole of this slice's answer to path-finding.

**The dock** is in front of the Starbase's east face, inside the safe zone. Ships inside a safe zone pass through each other, so two Miners on one point cannot jam; but on `SHIP_START_WORLD` they would be drawn on top of each other and of the Frigate arriving there. Each Miner has its own **berth** instead, in a row east of `SHIP_START_WORLD`: 2.5 and 5 tiles along x, at (49.5, 25) and (52, 25), shared by every player's Miners. Further east than the start keeps the straight haul from any point of the belt a tile clear of the Starbase.

**The stockpile** is one number per player, raised on delivery only, and kept with the player.

**Destruction.** A Miner at zero hull explodes with the small explosion and debris in its faction's colours, and its cargo is lost. After `MINER_RESPAWN_TICKS` (900, 15 s) it is back at its berth with full hull and shield and **its order kept**, so a Miner ordered to the belt goes back to it. Drones need no change: a Miner is a ship of another faction, and ADR-011's aggro and leash already cover it.

**Leaving and coming back.** A player's Miners leave the sector with them and come back with them, each where it was, with its phase, order and hold. While their player is away they do nothing.

**Kept.** The universe store keeps the stockpile and both Miners: each one's ship as the Frigate's is, its hold, its phase and the rock its order names. A restored server's Miners carry on with their cycle.

**Orders come from the mouse** (§5). Step 3's Debug test key, M, is gone (ADR-029).

---

## 5. The mouse — *built; [ADR-029](ADR/ADR-029-mouse-selection-and-orders.md)*

**Screen to world in one place.** The inverse of the isometric projection, at the current zoom and camera, is a `NeuronClient` function next to the forward one (AGENTS.md R6): `WindowToWorld` beside `WorldToWindowPixels` in `ViewLayout.h`, through the upscale pass and its inverse. Its test round-trips points through both.

**Picking** finds what is under the cursor in **reverse draw order**, so the frontmost sprite wins. It tests a sprite's **opaque pixels**, not its rectangle: an isometric scene overlaps rectangles everywhere, and a pick that is in front on screen must also be in front in the pick. The opaque pixels are a one-bit mask a pixel (`SpritePickMask`), built from the texels the GPU draws, for the Miner, the rocks and the Starbase: 14,383 bytes in all. Picking reads the very list the frame drew, so it picks what the player saw. **A left-click looks for own Miners and rocks** (a rock in front of a Miner stops it); **a right-click looks for rocks and the Starbase** (a Miner in front of a rock does not stop it). Other stations, other ships and the Frigate are never picked, so a click on them falls through to what is behind.

**What the buttons do:**

| Input | Effect |
|---|---|
| Left-click an own Miner (or its row in the HUD panel) | Selects it, alone. |
| Shift + left-click | Adds the Miner to the selection, or removes it. |
| Left-click anything else | Clears the selection. With Shift held, keeps it. |
| Right-click a rock, with Miners selected | `MineOrder` on that rock for each selected Miner. |
| Right-click the Starbase, with Miners selected | `DockOrder` for each. |

The wheel keeps zooming. A right-click does not change the selection. A destroyed Miner leaves it, since it comes back as a new ship. The click that brings the window to the front only does that. Before the world, the HUD is asked whether the click is its own; until step 5 it never is.

A selected Miner is drawn with a **selection bracket**, four corners round the opaque pixels of the frame it shows, and an order shows a **marker** for half a second on the rock, following it, or where the Starbase was clicked. Both are in `Art/UI/UI-Selection.aseprite` (made by `Tools/ArtGen/Selection.lua`), opaque, in the sample screen's selection cyan and none of the hull greys, and are drawn in the world's pixels, so they zoom with it.

**On the wire.** A new **`OrderRequest`** message carries a ship id and an order. The server checks that the ship exists, is a Miner, is owned by the sending connection's player, and that the rock exists. Anything else is dropped and counted, never trusted, because a client is not trusted with another player's ships. A refused order is dropped and counted (`DroppedOrders`); one that does not decode closes the connection. The order takes effect on the next tick. The client doesn't predict it: a Miner is a ship it watches, not one it flies.

---

## 6. The HUD — *built; [ADR-030](ADR/ADR-030-hud-mining.md)*

As far as the sample screen goes ([`HUD.md`](HUD.md) §10):

- **Top bar**: after the sector label, an ore icon and the readout `Ore 1 240`, thousands set apart with a plain space. It appears with the first `Stockpile`.
- **Miners panel**, bottom right, left of the ship panel: one row per Miner in berth order, showing its state (`Docked`, `To rock`, `Mining`, `Hauling`, `Destroyed 12 s`, the seconds rounded up), its hull bar and its hold as a bar out of `MINER_CAPACITY`. A selected Miner's row is highlighted. `Hud::MinerShipAt` gives the row under a click, so clicking a row selects as clicking the ship does (§5), and `Hud::HitTest` keeps a click on any panel from reaching the world.
- **Minimap**: the belt's rocks as grey dots 3, 2 or 1 cells across by size, the own Miners as blips in the faction colour, and a ring round each selected one.

The text is DirectWrite, as ADR-021 settles. The new pieces are nine-slice and plain slices in `Art/UI/UI-Hud.aseprite`, drawn by `Tools/ArtGen/Hud.py`.

---

## 7. What the protocol gains — *built; [ADR-022](ADR/ADR-022-universe-store.md), [ADR-023](ADR/ADR-023-asteroid-belt.md), [ADR-024](ADR/ADR-024-miners-and-mining.md), [ADR-029](ADR/ADR-029-mouse-selection-and-orders.md), [ADR-030](ADR/ADR-030-hud-mining.md)*

`FLIGHT_PROTOCOL_VERSION` is introduced in step 1, at 1 (there was none before). **It stays 1 through the merge of steps 1 and 2**: both were built in this unreleased MVP, so the rock records are part of version 1. **It stays 1 through step 3 as well**, built in the same unreleased MVP: the Miner's fields in `SensedShip` and the `Stockpile` message are part of version 1. **And through step 4**: `OrderRequest` is part of version 1. **And through step 5**: the snapshot's Miner slots are part of version 1 too.

- **`Hello{protocolVersion, playerId}`**, client to server, first. *Built in step 1 ([ADR-022](ADR/ADR-022-universe-store.md)).*
- **`OrderRequest{shipId, order}`**, client to server: ten bytes, the kind (5), the ship id, the order's kind (`Mine` or `Dock`) and the rock id (0 for `Dock`). *Built in step 4 ([ADR-029](ADR/ADR-029-mouse-selection-and-orders.md)).*
- **`SensedShip`** gains a flag `ownedByYou`, set for each player on the ships that are theirs (the owner's id itself is never sent), `mining`, and for own Miners their `cargo` and `phase`. A ship record is 30 bytes. *Built in step 3 ([ADR-024](ADR/ADR-024-miners-and-mining.md)).*
- **Rocks** (built in step 2, ADR-023): `RockEntered{id, size, ore, entryTick, entryWorld}`, `RockChanged{id, size, ore}`, `RockGone{id}`, and the whole belt in the first snapshot a player gets after their `Hello`, and again in the next one after a restore. `ShotEndReason` gains `Rock`.
- **`Stockpile{ore}`** for the player: a message of its own, sent after the snapshot of the tick it rose in, and once after their `Hello`. *Built in step 3 ([ADR-024](ADR/ADR-024-miners-and-mining.md)).*
- **`MinerSlot{shipId, respawnTicks}`**, one for each of the player's Miners in every snapshot, in berth order: the Miner's ship, or 0 and the ticks until it is back while it is destroyed. A slot is 6 bytes. *Built in step 5 ([ADR-030](ADR/ADR-030-hud-mining.md)).*

---

## 8. Done means — *proposed*

On the owner's machine, built through the solution in Debug and Release, run and looked at:

1. First run: the game starts as MVP 3 does, with two Navy Miners docked beside the Starbase and a belt drifting past outside the safe zone.
2. A left-click on a Miner selects it and draws the bracket. Shift + click selects both. A right-click on a rock sends them. They fly there, cut with sparks, fill up, haul to the Starbase, and the HUD's ore goes up on each delivery.
3. A rock shrinks Large → Medium → Small as it is mined and disappears at zero. New rocks drift in at the belt's upstream end.
4. A drone near the belt attacks a Miner. Destroyed, it explodes, its cargo is lost, and it comes back docked 15 s later and returns to the belt.
5. The Frigate can escort: shooting the drone off the Miners works as it does against the Frigate.
6. Closing the game and starting it again restores the ore, the Frigate where it was, the Miners mid-trip with their cargo, the rocks where drift has taken them, and the drones. Killing the process from Task Manager and starting again loses at most the last 5 s.
7. A save file with a wrong version or a flipped byte stops the game with a message naming the file. The file is untouched.
8. `--measure` at 25 to 400 sessions, each with its two Miners mining, records the checkpoint's cost on the tick thread (p50 and p99) and on the worker, next to MVP 3's columns, in step 1's ADR.
9. Tests cover:
   - a rock's position from its entry, on both sides;
   - the refill;
   - shrinking by ore left;
   - circle blocking and pushing;
   - `MineOrder`'s whole cycle and `DockOrder`;
   - the stall rule;
   - a Miner's destruction and its return with the order kept;
   - order validation (wrong owner, wrong class, missing rock);
   - `Hello` before anything else;
   - the store's round trip of every field, against the in-memory store and the chosen engine (the engine's tests in CI on Windows);
   - a refused save;
   - screen to world and back;
   - picking through overlapping sprites;
   - the belt and haul-line placement tests (§3).
10. The checkers pass, and nothing is linked beyond the Windows SDK and ADR-005's packages.

---

## 9. Steps — *proposed*

Each step is a PR of its own, merged before the next starts, with its ADR in the same commit (AGENTS.md §6). Steps 1 and 2 are independent and can be built side by side.

| Step | What | Why in this order |
|---|---|---|
| 1 — *built; [ADR-022](ADR/ADR-022-universe-store.md)* | The profile and `Hello`, `UniverseStore` with the engine chosen by measurement, checkpoints, and persisting what exists today (the Frigate, the drones). The refused save. | The riskiest decision and the one everything else writes into. Each later step then persists what it adds, in the same PR. |
| 2 — *built; [ADR-023](ADR/ADR-023-asteroid-belt.md)* | The belt: rocks, drift, refill, circle blocking on server and client, shrinking, drawing, the placement tests. Rocks persist (the `BeltState` and its encoding, written as `Universe.dat`'s `BELT` section since the merge of steps 1 and 2). | Server and client, and needs no Miner. Mining can be tested once this exists. |
| 3 — *built; [ADR-024](ADR/ADR-024-miners-and-mining.md)* | Miners, ownership, `MineOrder` and `DockOrder`, cargo, the stockpile, destruction and return. Tested through the server with orders given in code. | Needs the belt. The mouse is not needed to prove it works. |
| 4 — *built; [ADR-029](ADR/ADR-029-mouse-selection-and-orders.md)* | The mouse: screen to world, picking, selection, the bracket, `OrderRequest` and its validation. | Needs Miners to order. |
| 5 — *built; [ADR-030](ADR/ADR-030-hud-mining.md)* | The HUD: ore, the Miners panel, the minimap's rocks and Miners. | Client only. Needs step 3's records; can go beside step 4. |

Each step leaves the game playable: after step 2 the Frigate flies among drifting rocks, and after step 3 the Miners can be watched working, ordered by a test key in Debug builds only, which step 4 removed: after step 4 they are ordered with the mouse.
