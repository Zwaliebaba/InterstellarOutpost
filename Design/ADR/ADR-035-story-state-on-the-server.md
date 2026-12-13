# ADR-035 — The tutorial story is a step the server keeps per player, moved on by latched facts, persisted and sent beside the stockpile

**Status:** accepted, 2026-12-13, on the owner's request that day ("start on the server story state"). Builds item 3 of [`Story.md`](../Story.md) §7: the step, the triggers of §4, the skip, newcomer protection (§5, `Design.md` *Newcomer protection*) and persistence. The objectives and comms panels, the text, the Starbase lighting up and `STORY_ARRIVAL_WORLD` are not part of it.

## Context

`Story.md` §5 settles that the server decides progress: every trigger is a server fact, and the step is part of the player's persisted state beside the stockpile. It also settles that nothing is locked. A player can fire, order Miners and mine from the first second, and a goal already met is ticked as soon as it comes up. And it settles that until chapter 3 ends or is skipped, no other player can damage a newcomer and a newcomer can damage no other player.

## Decision

**1. The step.** `GameCommon/StoryStep.h` holds `StoryStep`, the goals in order: `Contact` (1.1), `FlyToStarbase`, `StopAlongside`, `LeaveSafeZone`, `DestroySentry`, `SendMiner` (3.1 and 3.2), `SendSecondMiner`, `DeliverOre`, and `Done` after the last. `Done` is also where a player who never had the tutorial stands. Story.md's 3.1, *select a Miner*, has no step of its own, because a selection is the client's alone and the server never learns of it. The client shows 3.1 inside `SendMiner` until a Miner is selected. `StoryChoice` is the answer to the skip offer, `GoOn` or `Skip`.

**2. The rules are one class.** `GameLogic/StoryProgress` keeps a `StoryRecord`: the step, plus each fact a goal asks for, latched when it happens whatever the step is then. The facts are: left the safe zone, destroyed a sentry, each Miner sent, delivered ore. `Advance(StoryView)` moves on through every goal met, in one call. A `StoryView` is what the server sees of the Frigate that tick: whether it exists, its distance from the Starbase's footprint, and its set speed. That is how "nothing is locked" works: a player who mined early passes chapter 3 the moment it comes up. The triggers are:

- **Contact** is left when the player answers, or sets a speed. Flying off counts as going on, so an impatient player is never stuck in front of a question.
- **1.2:** the Frigate within `STORY_NEAR_STARBASE_TILES` (3) of the footprint. **1.3:** set speed zero within `STORY_ALONGSIDE_TILES` (4).
- **2.1:** the Frigate's centre outside every safe zone (`SafeZones::InSafeZone`).
- **2.2:** a drone is destroyed after this player's laser struck it within `STORY_KILL_CREDIT_TICKS` (300). Every player who struck it in that window is credited, whoever struck last. A shot that only reached the shield counts. A ram does not: Story.md asks the player to learn the laser. Each drone `Ship` keeps the last tick each player struck it. `LaserShots::EndedShooters` gives the shooter's player for each ended shot, index for index, so a shot that lands after its Frigate was destroyed still credits its player.
- **3.2 / 3.3:** a `MineOrder` `OrderMiner` accepted for the first Miner / for both. A `DockOrder` is not one.
- **3.4:** the first delivery `WorkMiners` adds to the stockpile.

On `Done`, nothing is noted, so the record of a player without the tutorial stays as it started.

**3. Who has it.** `FlightServer::Connect` takes `_tutorial`. A new player with it starts on `Contact`; without it, on `Done`. A known player takes up their own story either way. `Main.cpp` passes `true`, because everyone who connects there is a person at a client. The measurement run and every test that does not ask stay on `Done`, so nothing they measure or check changed.

**4. Newcomer protection is one more case of who may damage whom.** `Combatant` gains `newcomer`. `CanDamage` is false between two different players when either is a newcomer, after the safe-zone check and before PvP's rule. Drones are untouched: they are the lesson. Shots pass through a newcomer, as they do through a ship in a safe zone. `StoryProgress::IsNewcomer` is true until `Done` **or the first delivery, whichever comes first**. The delivery ends it even ahead of `Done`, or a player could stay out of PvP for good by leaving one goal undone while their Miners work. The flag is held on each of the player's ships. It is set when a ship arrives (`CombatantOf`), and brought up to date by `MarkNewcomer` every tick and when a skip is read. Looking each ship's pilot up inside `Standing` would make every shot and ram pair pay a search.

**5. When it runs.** Facts are noted where they happen: orders in `OrderMiner`, deliveries in `WorkMiners`, kills in `RemoveDestroyed`. `UpdateStory` runs once a tick, after the last `RemoveDestroyed` and before the poses are recorded. It notes the safe-zone exit, builds the view, advances the story and marks the ships. A change shows in that tick's snapshot and binds the next tick's shots.

**6. The wire.** `FLIGHT_PROTOCOL_VERSION` goes to 4. `StoryStatus` (kind 6, server to client: the step) is sent after the first snapshot that follows a Hello, and again after the snapshot of any tick the step changed, as the stockpile is. Every player is sent it, so a client learns `Done` too. `StoryRequest` (kind 7, client to server: the choice) is taken on `Contact` and ignored on any other step. A malformed one closes the connection, as any malformed message does. `FlightClient` keeps the step (`Story`) and sends the answer (`SendStoryRequest`).

**7. The universe file.** `UNIVERSE_FORMAT_VERSION` goes to 3. Each player record ends with the step (1 byte) and the facts (1 byte: left the safe zone, destroyed a sentry, delivered ore, then one bit per Miner sent), so a player record is 163 bytes, up from 161. The new size is checked by `UniverseRecordTests::TheLayoutIsTheOneTheHeaderDescribes`. A step past `Done`, or a facts bit this version does not know, refuses the file. As ADR-022 decided, an older file is refused rather than migrated: a version-2 `Universe.dat` must be deleted, and the game says so.

## What it forecloses

- **A step is a goal, not a chapter.** The client keys its text by `StoryStep`. Adding a goal inside chapters 1–3 inserts an enumerator, which is a protocol and a file version.
- **Credit for a sentry is laser-only and time-boxed.** A future weapon has to strike through `StrikeShips` to count.
- **Protection is per player and binary.** Something in between, such as protection from players far stronger, is a new rule rather than a setting of this one.
- **Skipping is only possible before the first goal.** Once the player has answered, or flown off, the offer is gone, as Story.md §5 already said of declining.
- **The Starbase lighting up** on `Done` or the first delivery is still to be built. It needs the server's station state (ADR-034 left that out), which will read the story rather than the other way round.
