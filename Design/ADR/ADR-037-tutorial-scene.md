# ADR-037 — The tutorial's scene: ruins in the placement table, the Starbase lit by the story, and a first arrival given to Connect

**Status:** accepted, 2026-12-13, on the owner's request that day to build chapters 1 to 3 in full, "the scene has not changed, so it is difficult to follow the text". Builds item 2 of [`Story.md`](../Story.md) §7 except the claim template, which the owner deferred the same day: with one claim it changes nothing on screen.

## Context

[ADR-035](ADR-035-story-state-on-the-server.md) and [ADR-036](ADR-036-story-panels.md) built the story's state and its panels, but the scene they describe was not there. The Steward says the lights have been off for thirty-one years while every station shone. It says the Frigate jumps in facing a dark Starbase while it entered beside a lit one. [ADR-034](ADR-034-station-state-sprites.md) had drawn every building's `Dark` and `Destroyed` states and the Starbase's `PowerUp`, and the client draws whatever state it holds, but every station started On and only F10 changed one. `Story.md` §3 asks for three things: the thirteen ruins dark and the Spacestation and Depot as cold wrecks; the Starbase dark until the player's first delivery of ore, or a skip (§5), then lighting up, per player and persisted; and the first arrival at `STORY_ARRIVAL_WORLD` (54, 25), facing the Starbase, with every later arrival at `SHIP_START_WORLD`.

`StationStates.md` §5 puts a station's integrity and power on the server, sent on the wire. None of that exists yet, and none of it is needed for the ruins, which never change in chapters 1 to 3.

## Decision

**1. The ruins are a start state in the placement table.** `StationPlacement` gains `startState`, `RUIN_DARK` (intact, unpowered) by default and `RUIN_WRECK` (destroyed) for the Spacestation and the Depot. The Starbase starts dark too. `FlightScene::Load` gives each station its start state directly, with no change of state, so no explosion plays. `Station::changedMs` is empty for a start state, and a wreck smoulders only for `WRECK_SMOULDER_MS` after a change, so these wrecks are cold from the first frame. The server reads only the footprints, so a wreck blocks as the station did (`Story.md` §3: "keep their places and footprints").

**2. Whether the Starbase is lit is part of the story, worked out on the server.** `StoryProgress::StarbaseLit` is true from the first delivery of ore, at any step, and on `Done`, whether the tutorial was finished, skipped or never had. It reads the `StoryRecord` ADR-035 persists, so it persists with no change to the universe format. `StoryStatus` carries it as a byte after the step (`FLIGHT_PROTOCOL_VERSION` 5). The server keeps the last status it sent each player and sends a new one whenever either field differs. A delivery ahead of chapter 3 lights the Starbase without moving the step, and it is still sent. On the client, `FlightScene::SetStory` sets the Starbase from the first status it hears with no effect: a returning player's Starbase was lit long ago. After that, a change goes through `SetStationState`, which plays the `PowerUp` drawn for it.

Waiting for the server's station state (`StationStates.md` §5) was the alternative. It would make one Starbase's light a fact of the sector rather than of its player. But the light is per player by the owner's decision (`MVP-Mining.md` §0, 10), and the facts that turn it on are already the story's. When stations get server state, a claim's Starbase can take its power from this.

**3. The first arrival is an argument to `Connect`.** `FlightServer::Connect` takes `_firstArrivalWorld`. A new player given one arrives there the first time, facing the Starbase's middle (`FacingToward`), and the arrival event is there too. `arrivalWorld`, where the Frigate comes back after destruction and what a record keeps, stays `_arrivalWorld`. A known player never uses it. `Main.cpp` passes `STORY_ARRIVAL_WORLD` with the tutorial. The tests, the measurement run and anything else that connects without it arrive where they ask, as before. That keeps every existing test's placement of a tutorial pilot and needs no rule of the form "tutorial means here".

## What it forecloses

The ruins are the same for every player and fixed in code. A ruin that a player could repair or power up, as chapters 4 to 6 may want, needs the server's station state, and `startState` becomes that state's initial value. Two clients of one player can't disagree on the Starbase, but another player flying past sees the Starbase as their own client holds it, which today is their own light. That doesn't matter while there is one claim. Once claims are stamped, each claim's Starbase needs its owner's light on the wire.

## Verified

On Linux with clang against stub Windows headers:

- GameCommon, GameLogic and NeuronServer suites: 265 tests pass, including new tests for the start states, `StarbaseLit`, the first arrival (position, facing, arrival event, the kept arrival point) and the lit status sent on a delivery ahead of chapter 3. A mutation that sent the status only when the step changed failed that last test.
- `FlightClientTests`, `HudTests` and `StoryTellerTests`: 47 pass.

`FlightScene` and `Main.cpp` compile only on Windows, in CI. Nobody has run the game to look at the scene yet.
