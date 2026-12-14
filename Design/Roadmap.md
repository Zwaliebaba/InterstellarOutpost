# Interstellar Outpost — Roadmap to v1

The order of work to the first finished version, drawn up on 2026-12-14 from the owner's answers to the design review ([`DesignReview-2026-12-14.md`](../DesignReview-2026-12-14.md), §6 and §7). [`Design.md`](Design.md) holds the decisions. This file holds their order and what each phase needs before it starts, and it decides nothing. One thing in it is kept current: the **Seen** column below. The rest is a plan as written on its date, and the code references in it are those of that date.

## The line

v1 is finished when the owner and at least two friends have played four weekly sessions in a row on one universe that was never wiped, and each of them has reclaimed a claim (`Design.md` §1, *Finished, v1*). Everything outside *Scope, v1* is parked.

## How a phase runs

1. **Questions first.** Each phase below lists what it needs from the owner. The answers become rows of `Design.md` before any code is written.
2. **Small steps.** A phase is built in steps, one pull request each, with CI green, and each opening with the owner's block. An engineering decision is an ADR in the same commit as the change; the next number is ADR-039.
3. **Seen.** The owner runs the phase's "Done means" list on Windows, in Debug and in Release, and dates each item in place. What fails is fixed and run again.
4. **Then the next.** No phase starts while the last is unseen, and one is open at a time (`Design.md` §1, *Seen before next*).

## Phases

| | Phase | Adds | Done when | Seen |
|---|---|---|---|---|
| P0 | Seen | Nothing. What is built is run and dated, and the record is made true | All 42 items of the five lists are dated, and what failed is fixed and run again | |
| P1 | Two machines | Hosting beyond this machine, the join code, a refusal that names both versions | A friend has played an hour from another machine, and what they said is in the play log | |
| P2 | Ore buys | Ruins restored for ore, Miners 3 and 4, repair, the cost of a lost ship, the reclaimed ending | In one session the owner chose between purchases and ran short of ore at least once | |
| P3 | Two claims | A claim for each player on a grid, names and markers, the group. Saves must load from here on | Two friends each hold a claim and found each other without help from outside the game | |
| P4 | Stakes and a front door | Drones that grow, escorts, the raider and absence rules, sound, the start screen, a Release build to hand over | A universe has survived two sessions and a new build | |
| P5 | Four sessions | Tuning only | *Finished, v1* is met | |

**Why this order.** P1 comes first because nothing has yet crossed a real network, which makes it the largest technical unknown left, and because it needs no design answer. P2 comes before P3 so that the loop is worth sharing before each friend is given a claim. Two costs are accepted. In P1 the guests share today's one Starbase and its belt, and since the group does not exist before P3 they can damage each other outside the safe zone once their newcomer protection ends. Between P2 and P3 only one player has ruins to restore, so P2 is judged by the owner alone.

## P0 — Seen

No features. Two strands run side by side.

**The owner, on Windows.**

- Run the five "Done means" lists in Debug and in Release, and write the date and the commit beside each item: MVP-Flight §9 (11 items), MVP-Combat §8 (8), MVP-Network §7 (7), MVP-Mining §8 (10), HUD §9 (6).
- Play chapters 1 to 3 from a fresh profile, once through and once skipping. `Story.md` has no list, so an agent drafts one from its text first.
- Play for thirty minutes with no list, and start the play log: one dated line for each thing noticed.
- Make the Release measurement at 16 players, `InterstellarOutpost.exe --measure 16 clustered quic <seconds> mining` and again with `spread`, and set the bandwidth figure from `measure.csv` (`Design.md` §2, *Bandwidth*).
- Ask the friends two things: is it Windows 11, and has the processor AVX2?

**An agent, in one pull request that changes documents and comments only.**

- A dated note at each passage the answers of 2026-12-14 made stale, starting with MVP-Mining §0 items 9 and 15 and the comment "ships of one faction are allies" in `GameCommon/FlightProtocol.h`.
- The review's lists N1 and N2 (§5.4): the contradictions already found, and an "Amended by" line in the nine older ADRs. One more found since: ADR-022 still gives the universe format as version 1, and the code is at 3.
- `AGENTS.md` and the pull request template are the owner's files, so these are proposed for approval: one clause in "What the owner has settled" to match MVP-Flight, which records game-wide decisions in `Design.md` and a slice's own in its §0; the habits of *How it is built and recorded* in §6; the owner's block at the head of the template.

**Needs from the owner:** where the play log lives. Proposed: `Design/PlayLog.md`.

## P1 — Two machines

**Needs from the owner first.**

- Which overlay network, and which UDP port the host listens on.
- Whether P1 gets a build document. It would be the fifth, which reopens *Build documents*. Proposed: no. A phase is specified by its rows in `Design.md`, its ADRs and a "Done means" list in this file.

**Work.** ADR-039 records hosting beyond loopback; ADR-019 left a server on another machine as "a new decision".

- `NeuronServer/QuicListener` binds a chosen address and a fixed port. Today it binds loopback (`QuicListener.cpp:250`) on port 0 (`Main.cpp:341`).
- `NeuronServer/ServerCertificate` gives a fingerprint that survives a restart. The private key already persists in the user's key store, and the certificate is remade at every start. So either the certificate is kept as well, or the fingerprint is taken of the public key. The ADR chooses.
- `NeuronClient/QuicClientTransport` connects to a given address and port and pins by fingerprint. Today the address is the constant `127.0.0.1` and the pin is a copy of the certificate handed over inside the process.
- The join code is the address, the port and the fingerprint as text with a checksum. Encoding and decoding live in `NeuronCore` and are tested both ways.
- The refusal. Today the server closes a client of another version without a word (`FlightServer.cpp:152`), and the player reads "The connection to the server closed." The server sends its version and the reason before it closes, and the leading bytes of `Hello` are frozen so that any build can read the version of any other. The protocol version is raised.
- The executable gains `--host <port>` and `--join <code>` beside `--quic-check` and `--measure`, and the host shows its code. The start screen waits for P4.
- `--quic-check` gains a case that does not use loopback.
- The hand-over is a Release build zipped by hand, with the licence notices ADR-005 leaves to the owner and a note: Windows 11, AVX2, the overlay network, and the firewall prompt the host will now see.

**To check on the first connection, unverified here:** an overlay network lowers the path's MTU, and QUIC needs 1,200 bytes of UDP payload to pass.

## P2 — Ore buys

**Needs from the owner first** (`Design.md` §2, *Spending and loss*).

- **Which restored buildings do something a player feels, and what.** Without this the phase is thirteen purchases with no choice among them, and its "done when" cannot be met.
- Starting prices: a ruin (eleven are dark and two are wrecks: one price or two?), a Miner, a repair. Income today is about 470 ore a minute with two Miners.
- The state a destroyed Frigate returns in, and how a repair is asked for: a button, or by docking.
- The Steward's words for a reclaimed claim.

**Work.**

- Station state moves to the server, held per claim and with an owner from its first line, so that P3 does not rebuild it. `StationStates.md` §5 is the design; today only the client holds it (`GameCommon/StationState.h`). The placement table's `startState` becomes the initial value, as ADR-037 foresaw.
- Three commands: restore a ruin, buy a Miner, repair. The server checks the owner and the price and lowers `Pilot::stockpileOre`, which nothing lowers today.
- `MINERS_PER_PLAYER` (2) is an array size in the pilot, the player record, the story record and the snapshot. Miners become a count of up to four, with a berth each.
- Loss: a Miner's free return after 900 ticks becomes a purchase, with the floor. The Frigate's return stays free.
- The claim panel in the HUD, where the sample screen has its build tab: the ruins with their prices, the Miners, repair. Panels already take a click before the world does.
- The story gains the standing goal and its end.
- Prices sit in a tuning header of their own, each pinned by a literal in a test.
- The protocol version and the universe format are raised. Wipes are still free.

## P3 — Two claims

**Needs from the owner first.**

- How a player's colour is chosen, now that a faction is a colour and not a side. Every player is Navy today.
- How a player who has left the group comes back (`Design.md` §2, *Groups*).
- How a commander's name is entered before the start screen exists. Proposed: a `--name` switch here, a field on the start screen in P4.

**Work, in six steps, each merged on its own.**

1. **The claim template.** The fourteen placements, the belt, the four drone routes, the berths, the safe zone and the two arrival points are single globals in absolute tiles today (`StationField.h`, `AsteroidBelt.h`, `DroneRoutes.h`, `Mining.cpp`). They become one template placed at a claim's origin. With one claim nothing behaves differently, and the tests say so.
2. **The grid.** The server gives a new player the next free slot, with 28 tiles between the claims' edges as a tuning constant. The claim, its owner and its slot are stored.
3. **The layout on the wire.** The sector's claims are sent at join, and the client stops compiling the field in. Stations, zones and belts are drawn and predicted for every claim.
4. **The group** replaces the faction in the two places a side is decided: `CanDamage` (`GameLogic/Combat.cpp`) and sensor coverage, which is built per faction today. Leaving the group is a command.
5. **Names and markers.** The name goes in the profile and in `Hello`. Other players' ships carry a tag, and known claims show at the minimap's edge with their distance; a blip beyond the edge is dropped today.
6. **Saves.** From this phase's universe on, an older file must load. A format change carries a migration and a test that loads a kept file of each earlier format, and the game copies the file under its date before opening it. An ADR, amending ADR-022.

## P4 — Stakes and a front door

**Needs from the owner first** (`Design.md` §2: *Drones*, *Escorts*, *Safe zone, after a fight*).

- How the sentries grow. Inside *Scope, v1* a drone is a Destroyer with 60 hull and no shield, so "heavier" means a tougher Destroyer and not a new class.
- Escorts: which class, how many, the price and the orders.
- Whether a zone's owner may fire from inside it at a raider who has lost protection.
- The dozen sounds, by name.

**Work.** The two halves share no code, and can be seen separately if the owner prefers.

- *Stakes.* Drones per claim, their number and strength a function of the ruins restored, from a tuning table. Escorts bought at the claim panel: `MoveTo`, `Attack` and `Follow` already exist on the server for the drones, and only `Mine` and `Dock` are on the wire. A fleet panel with move and attack buttons. The raider rule: a ship remembers the tick it last damaged another player's ship, and for 1,800 ticks its safe zone does not protect it. Absence: a departing player's ships are erased on the next tick today, and outside a safe zone they stay for 15 to 30 seconds.
- *The front door.* Sound through XAudio2 in `NeuronClient`, the sounds generated by a script under `Tools/`; an ADR. The start screen is the first application state above flight and the first typed text, since the window handles no `WM_CHAR` today: Host, Join with a pasted code, the name, volume. A script under `Build/` gathers the Release build, its sprites and the notices, and the game checks for Windows 11 and AVX2 at start and says what is missing.
- The Release measurement at 16 players again, this time with claims.

## P5 — Four sessions

Tuning only. The owner changes the tuned numbers, agents fix what the play log reports, and nothing new is built. The four counted sessions start on a fresh universe that is never wiped.

## Where this plan is weakest

1. **P0 is the owner's hours on Windows and nobody else's.** By *Seen before next* nothing starts until it is done.
2. **Every answer of 2026-12-14 took the review's recommendation.** The plan is one line of reasoning that was accepted, not one that was tested. Play is the first independent check: the free half-hour in P0 and the friend's hour in P1 can change P2 to P4, and should be allowed to.
3. **P2 has no game in it until the owner says what restored buildings do.**
4. **P3 is the largest phase.** Six single globals become per-claim and the save policy starts in it, which is why its first step changes no behaviour.
5. **No estimate here is measured.** Only P5's length is known: four weeks, by its definition.
