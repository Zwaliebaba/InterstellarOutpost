# Design review, 2026-12-14

A review of everything under `Design/` at commit `3dd8581`: 8 documents, 38 ADRs and 2 reference images (582 KB, about 97,000 words), with a sample of the code and art taken only to test what the documents call built.
It was run as a lead with 13 reviewing agents: four read the corpus into ledgers, seven reviewed it each through one lens, and two tried to refute what the seven found. §8 gives the method, the coverage and what was not verified.

**Nothing in this report is a decision.** `Design.md` records only what the owner decided, so every solution here is a proposal, and §6 turns them into questions.
Nothing was built or run, and no tracked file was changed. Figures marked *derived* are arithmetic on the documents' own numbers. Statements marked *unsourced* are judgement from general knowledge, not from the corpus.

**How to read it.** §1 is the verdict. §6 is the 26 questions, and answering them is what this review asks of the owner. Those two parts are written to stand alone. §2 to §5 and §7 are the evidence and proposals behind them, and §8 is method and limits. The report is long, which is the fault finding 19 describes; §1 and §6 together are about a quarter of it.

Short names used below: DM `Design.md`, ST `Story.md`, SS `StationStates.md`, HUD `HUD.md`, MF/MC/MN/MM the four `MVP-*.md` documents (Flight, Combat, Network, Mining), AG `AGENTS.md`. `L` is a line number at `3dd8581`.

---

## 1. Verdict

**Yardstick.** Success is a finished, fun game that the owner and a few friends play. "MMO scale" is a technical goal of the build, not an audience. Market, monetisation and live operations are out of scope.

**Judgement.** On the design as written today the answer is no, and not because what exists is weak. None of the three words in the yardstick is in the design yet:

- **Finished.** No document says what the first finished version is. `roadmap`, `milestone`, `victory`, `endgame` and `win condition` each have no hit in `Design/`. The last scheduled thing is MVP 4, and after chapter 3 of the story the standing goal is "Keep the ore coming ... until chapter 4 exists" (ST L187).
- **Fun.** The game the documents describe is complete for two to five minutes (*derived*), up to the first delivery of ore, which DM L138 calls "the end of the first session". After that ore rises at about 470 a minute (*derived*), whether or not anyone is at the keyboard, and buys nothing. No system has been recorded as passed by play on the owner's machine, and the words `fun` and `playtest` appear nowhere in `Design/`.
- **Friends.** The server listens on `127.0.0.1` only (MN L87; `NeuronServer/QuicListener.cpp` L250), no document says how a second person would host or join, and a second player has no claim to arrive at. The word `friend` appears nowhere in `Design/`.

**With four conditions the answer becomes a qualified yes.** The four Blockers are four decisions of the owner's and, by my estimate, four builds of the size this project has already done four times. The engineering is ahead of what the yardstick needs, not behind it.

1. A finish line is chosen and written into `Design.md`, at the size of route F1 in §7 ("reclaim the claim, with friends").
2. Play comes before more building: each existing "Done means" list is run on the owner's machine and its result dated, and no new slice starts while the last one is unseen.
3. Within the next three builds the loop is closed (ore buys something) and one friend has connected from another machine.
4. The record stays true at low cost: a change marks the text it makes stale in the same commit, one slice is open at a time, and `Design.md` §2 lists the decisions that block.

**Confidence.** Medium that F1 can be reached if the four hold: the evidence is the pace and quality of what is built, and that every Blocker is a gap in decisions rather than in ability. Low on whether it will be fun: no review of documents can tell. The corpus records at least five runs of the game on Windows, and in the three where the owner's reaction is written down it led to a change each time (ADR-033, ADR-037, ADR-038). Play is where the information is.
Fairness requires one caveat: the corpus is two days old (every decision is dated 2026-12-12 or 2026-12-13). A design two days old without an ending is normal. What the review weighs is the direction of those two days: 38 ADRs and four slices went into flight, combat, networking, persistence, mining and art for twelve ship classes, while the rules of play are 8 rows and 0.4% of the bytes in `Design/`.

**What I would not agree with, if asked.**
"Hundreds of players" as a current target: it has no number, no machine and no pass mark, and it directs work the yardstick does not need (finding 15).
Building the fourth slice in parallel with the owner's check of the third (MM §0 item 15): it is how "built" came to outrun "seen".
A documentation overhaul now. One lens proposed one, about 21 pull requests by the verifier's count against 17 merged since the restart. The fault does not justify it yet (§5).

### Signs to watch, month by month

| Sign | Healthy | Cut or stop |
|---|---|---|
| Seen on the owner's machine | Every built slice has a dated run by the owner | A slice lands while the one before has no dated run: stop building until it has |
| A second person | A friend has played in the last month, on a universe file older than that session | Two months with no second machine connected: stop all work on scale, sectors and the server split until one has |
| The loop | In a session the player chooses between things to buy | Ore still only rises after the next two builds: nothing else is worth building |
| Scope | The v1 lists of ships, stores and weapons do not grow | A class, a store or a weapon is added before v1 is finished: cut it back |
| Paper | Bytes of `Design/` per build fall (146 KB today); open questions for the owner fall | The owner spends more hours reading records than playing for a month, or a stale passage twice causes a wrong build the tests missed: make the change of structure in §5.5 |
| Fun | After a session a friend asks when the next one is | After four sessions nobody asks for a fifth: the core loop is the problem, not the content. Return to "Core of play" (DM L27) before adding a system |

### The five gaps that matter most

1. **No definition of finished**, and no goal after the tutorial (finding 1).
2. **Ore has a source and no sink**, so the loop ends at the first delivery (finding 2).
3. **A friend cannot join**: no hosting, no address, no way to trust the server's certificate, and no claim to arrive at (findings 3 and 4).
4. **Nothing is verified by play.** 42 acceptance items and none recorded as passed; 18 of 38 ADRs still carry a "not run on Windows" note that nobody has cleared (finding 5).
5. **What players are to each other is undecided**: who is an ally, what a loss costs, what happens to an outpost while its owner is away (findings 6 to 8).

### The three documentation risks

1. **Text made stale by a later change is left in place.** About 70 such statements after two days. Tests pin the rules that matter most, but one change to how drones fire got through with nobody deciding it (finding 18).
2. **The record grows faster than one person can read it.** About 97,000 words in two days, of which about 9% is the owner's own decisions; `Design.md` itself is 45% art record and shows three times what changed in a diff (findings 19, 20).
3. **What the owner has seen is written nowhere.** "Built" covers things nobody has watched run, so the length of the queue is invisible (finding 21).

None of the three threatens the next few builds, and §5 answers them with habits, not a restructuring. They become a real cost at about the sixth build if the growth holds.

---

## 2. What is strong and should not change

- **The server is the authority from the first slice.** The game talks through `Transport`, the server already runs behind QUIC in the same process, and the client/server split is held by project references and a checker. The multiplayer goal needs a listening address and a trust decision, not a rewrite.
- **Vertical slices that end in something playable.** Flight, combat, network, mining and three story chapters each landed as a whole, with a "Done means" list. The first minutes are designed end to end: arrive, fly, fight, send Miners, deliver, and the Starbase lights up.
- **Rules held by tests and bake checks rather than by rereading.** The safe zone's margins, the drones' routes and the palette lock fail a build when broken.
- **Documents and code agree.** Of 40 statements sampled by a fixed rule, 36 match the code or art and none describes something the code lacks. Of about a thousand links, section references and ADR mentions, none is broken.
- **`Design.md`'s contract**: settled and open are separate, each decision is dated, and "a task that depends on it asks the owner first" (DM L3). §5 proposes habits that keep this contract, not a replacement for it.
- **§0 "Owner's decisions"** at the head of each document, the *settled / proposed / built* tags, and "What this forecloses" in every ADR. The last is the most useful heading in the corpus for a later reader.
- **Honest status.** Documents say plainly what was not run on Windows, and figures state how they were measured. The review could count what is unseen only because the documents admit it.
- **A `Design.md`-only commit for an owner's decision** ahead of the commit that builds it (`c067f64`, then `970ac03` nine minutes later). It gives the owner a two-line diff to approve.
- **The owner's own play finds real defects.** In each of the three recorded runs where the owner's reaction is written down, it led to a change. It is the highest-yield review this project has.

---

## 3. Completeness matrix

Levels: **0** absent, **1** named, **2** sketched, **3** specified, **4** built (the documents say so), **5** built and verified by play on the owner's machine.

**No row reaches 5.** No "Done means" list is recorded as passed, and the two fixes that followed the owner's play are themselves recorded as "Not built with MSVC, not run on Windows" (ADR-033 L98, ADR-038 L29). CI is set up to compile and unit-test whatever is merged (no CI result was visible to this review), so every 4 below reads "built and tested, not yet seen by the owner".

"v1" in the last column is route F1 of §7. Where two lenses gave a row different levels, the level here is mine and the note says why.

| System | Level | What is missing for the next level | Needed for v1? |
|---|---|---|---|
| **Flying and fighting** | | | |
| Piloting and controls | 4 | A recorded pass of MF §9. MF §4 still describes 16 facings and 45 ms steps | yes |
| Laser, shields, damage, ramming, destruction, respawn | 4 | A recorded pass of MC §8 | yes |
| Mass driver, missiles, space mines | 1 | Every rule. Named once (DM L64); effect art exists | no |
| The cost of losing a ship | 2 | A rule. "Nothing is lost: what death costs is a question for the persistent universe" (MC L82) | yes |
| Repair of ships | 0 | Everything. Hull never recharges; being destroyed is the only way back to full hull | yes |
| **Ships** | | | |
| Frigate (the player's ship), Miner | 4 | Recorded passes. Nothing improves or changes a ship | yes |
| Destroyer | 4 as the sentry drone, 1 as a class | Role, figures and price as a player's ship | yes, or another second combat hull |
| Carrier and Fighters, Electronic Warfare, Tanker, Colony ship, Cruiser, Battleship, Freighter, Probe | 1 (EW 2) | Everything. Each is drawn at 64 facings. No fuel exists for the Tanker to carry | no |
| Acquiring ships | 1 | Price, time, limit, which classes, where. Miners are "a fixed set of slots" (ADR-030 L84) | yes |
| Orders and fleet command | 2 (Miners' orders 4) | Orders to any ship but a Miner; groups; box selection | yes, a small form |
| **Economy and outpost** | | | |
| Mining ore | 4 | A recorded pass of MM §8 | yes |
| Spending | 1 | Everything. "Spending it is a later slice" (MM §0 item 3) | **yes: Blocker 2** |
| Resources beyond ore | 1 | The list (open, DM L154) | owner decides; recommended no |
| Building and the outpost | 2 | What each building does, its price and time, where it may stand, who owns it | yes, as restoring ruins |
| Station states: art and drawing | 4 | Seen on the owner's machine | yes; the art is made |
| Station state on the server (power, integrity, wire) | 3 | Building it: "None of that exists yet" (ADR-037 L9) | yes |
| Station damage and repair | 2 | What damages a station, whether it shoots back, repair price | later in v1 |
| Research | 1 | Anything to research | no |
| **Other players and the enemy** | | | |
| PvP rule, safe zone, newcomer protection | 4 | Never exercised between two people | yes |
| Factions | 2 (colours 4) | What a faction is in the rules; PvP ignores it (ADR-012 L13) | yes, in some form |
| Sensors, by faction | 4 | Built to a rule the owner has since replaced (DM L33: a group, "not the whole faction") | yes |
| Sensor groups and allies | 2 | How a group forms, its size, joining and leaving (open, DM L151) | **yes: finding 6** |
| Drones (PvE) | 4 | Nothing makes them grow or change | yes |
| Aliens | 1 | Behaviour, art, where and when they appear | no |
| An outpost while its owner is away | 1 | A rule. Raised as a question in ADR-022 L135 and ADR-024 L148 | yes |
| Finding and recognising another player | 1 | Names, markers, any pointer to a neighbour (HUD L39: ships have no names) | yes |
| **Universe** | | | |
| Claims | 2 | The template (deferred, ST L224), placement (open, DM L153), spacing | **yes: Blocker 4** |
| Sectors and FTL | 2 | How many, the charge-up, why a player would go | no: one sector holds a few friends |
| Persistence and identity (a local profile) | 4 | A dated run by the owner. ADR-022 L139 still says "Nothing here has been run on Windows", which a later run on a fresh universe (ADR-028 L38) has overtaken | yes |
| The life of a save | 4, as settled: a save dies with each format change | A rule for the first universe worth keeping | yes |
| Hosting and joining from another machine | 1 | The server reachable from outside, an address to give, the certificate hand-over. One lens put this at 0; it is 1 because MN §0 item 1 and ADR-019 L97 name it as later work | **yes: Blocker 3** |
| Scale ("hundreds of players") | 2 | A number, a layout, a machine, a pass mark. Every measurement so far is from a Linux container | no; a v1 number is enough |
| **Story and interface** | | | |
| Story and tutorial, chapters 1 to 3 | 4 | "not yet run on the owner's machine" (ST L224, L226); names and lines are unread drafts | yes |
| Story, chapters 4 to 6 | 2 | Chapter 4 waits on spending, 5 on research and orders, 6 on sectors and aliens | owner decides |
| Long-term goals and endings | 1 | Any goal past chapter 3 | **yes: Blocker 1** |
| HUD, the parts built | 4 | "not yet run on the owner's machine" (HUD L3) | yes |
| HUD, what the sample screen shows and the game lacks (five stores with hourly income, population, four tabs, order buttons, names, minimap buttons) | 1 (income as a rate 0) | The systems behind them, and a statement of which are promises | partly |
| Pause and game speed | 1, and it cannot rise | Nothing: "Nothing pauses the game" in a shared universe (ST L55). HUD L35 lists it as merely not yet built | no |
| Menus, settings, front door | 1 | Everything: start, quit, an address to join, key help, volume | yes, a small one |
| Audio | 1 | Any decision. Named only in two "out" lists | yes |
| Trade, salvage, chat | 1 | Everything | no |
| **Getting to finished** | | | |
| Acceptance checks on the owner's machine | 3 | 42 items in five lists, none recorded as passed. One lens rated "playtesting" 2 and another 0; split here into this row and the next | yes |
| Playing for fun, alone or with a second person | 0 | A routine, a record, a first session | yes |
| Tuning method | 1 | "Tuned by feel" is stated in three documents with no target, routine or record. One lens rated this 2 for the tuning headers; the headers hold the numbers, not a method | yes |
| The definition of finished | 0 | Everything | **yes: Blocker 1** |

**The economy in one sentence**, from lens B's trace of every store: ore is the only resource with a source, and it has no sink; hull is the only store with a drain, and its only refill is being destroyed.

**Art against rules.** 3 of 12 drawn ship classes, 1 of 4 weapons and 1 of 28 drawn buildings have rules. Of the 13 ruins on the claim, 5 lie inside the safe zone, 7 outside, and one straddles its edge (*derived* from the placement table and the 12-tile radius).

---

## 4. Findings

21 merged findings, 4 Blockers and 17 Majors, then 18 Minors as a table. The seven lenses returned 84 findings between them; duplicates are merged here and the lens findings behind each are named in brackets (A player experience, B systems and economy, C universe and multiplayer, D scope, E consistency, F documentation, G drift). Each ends with the question it puts to the owner in §6.

**Severity.** Blocker: the yardstick cannot be met without it. Major: it will cost a rebuild, a wiped save or a spoiled session if left. Minor: worth fixing when next in the file.

**Verification.** Two verifiers tried to refute the 84 lens findings and lens E's 18 contradiction rows. No finding was refuted. 60 were confirmed, 18 restated, 5 were already known to the documents, and 1 was not re-checked; two of the 18 contradiction rows were refuted. Restatement mostly meant a lower severity, and on the documentation side it turned four of eight Majors into Minors. What follows is the restated form, and §8.4 gives the verdict for each.

### Blockers

#### 1. Nothing says what "finished" is, and there is no goal after the tutorial
[A2, B2, D1]

The last thing scheduled anywhere is MVP 4. After chapter 3 "the objectives panel holds one standing goal, *Keep the ore coming*, with no trigger, until chapter 4 exists" (ST L187). Chapters 4 to 6 are an outline that waits on spending, research, sectors and aliens (ST §6). No document names a first finished version, an ending, or what would count as done; `roadmap`, `milestone`, `victory`, `endgame` and `win condition` have no hit in `Design/`.
It matters more than any other gap because every cut depends on it. Twelve ship classes, 28 buildings, sectors, aliens and "hundreds of players" are all equally in scope until something says they are not.

**Options.** Three finish lines, costed in §7: (F1) reclaim the claim, with friends; (F2) the sample screen made true, in one sector; (F3) the settled design entire.
**Recommended.** F1, with a finite ending: the claim is reclaimed when its last ruin is lit, the Steward says so, and play goes on freely after it. "Finished" is then testable: four weekly sessions in a row, the owner and at least two friends, on one universe file that was never wiped, each having reclaimed a claim. → Q1, Q2.

#### 2. Ore has a source and no sink, so the loop ends at the first delivery
[A1, B1, D2]

Two Miners bring in about 470 ore a minute (*derived*: 100 a cycle of 24 to 26 seconds each). Nothing costs ore. "What the stockpile is spent on" is listed as open (DM L154), "Spending it is a later slice" (MM §0 item 3), and no code path subtracts from the stockpile. Ten other things wait on this one answer, by lens B's dependency trace: building prices, repair, chapter 4 of the story, the cost of loss, acquiring ships, research prices, the Build tab, the Miners' slots, the tuning of every mining figure, and a goal after chapter 3.

**Options.** (a) Ore restores the claim's ruins, which already stand in the scene and are drawn in eight states. (b) Ore buys ships first. (c) Both at once.
**Recommended.** (a) first, with two more Miner slots as the first purchases, then (b) as escorts (finding 11). The ruins give the sink, visible progress and the ending in one mechanism, and the art and the state thresholds exist. Its weak point should be said plainly: a ruin that only lights up is a cosmetic sink. So at least three restored buildings should do something a player feels, chosen by the owner from a short list (a Miner slot, repair at the Starbase, a berth for an escort).
Lens B drafted starting prices to tune by play, not to adopt: Miner 3 and 4 at 2,000 and 6,000 ore; the power plant first at 3,000; other 2×2 ruins 3,000 and 1×1 ruins 1,500 each; the largest two at 6,000 and 20,000; hull repair at 5 ore a point. The whole claim comes to about 55,000 ore, near two hours of mining (*derived*).
**A caution no lens raised, from the verifier.** Ore needs no play. A Miner returns to its rock after each delivery (MM L51) and comes back from destruction with "its order kept" (MM L137), so about 28,000 ore an hour arrives with the client left open, and a hosting owner's Miners work all evening. Any price in ore is then a price in waiting, unless unattended mining costs something. Two later answers supply that cost: a lost Miner is paid for (Q8) and the drones grow with the claim (Q10). The sink should not be tuned before those two exist. → Q3, Q4.

#### 3. A second person cannot join, and no document says how one would
[A3, C1, D3, C11]

The listener "binds `127.0.0.1` ... no other machine can connect" (MN L87; `QuicListener.cpp` L250). The second human client is "later" (MN §0 item 1), and how another machine would come to trust the server's certificate "is a new decision" (ADR-019 L97). MN L9 understates the step: "only the address it listens on changes". What is actually undecided:

- **Who hosts.** The server is Windows only (DM L20), so in practice the owner's PC.
- **How the friend finds and trusts it.** The certificate is made fresh at each start, so nothing stable exists to hand over.
- **How the packets arrive.** Nothing in `Design/` mentions a router, a forwarded port or an overlay network. QUIC runs over UDP, and a home router passes nothing inward by default (*unsourced*).
- **What a mismatch looks like.** The protocol is at version 5 while the ALPN string is still `interstellar-outpost/1`, so a friend on an older build sees only "The connection to the server closed."
- **Which Windows the friend has.** ADR-005 chose the Schannel build of MsQuic. QUIC needs TLS 1.3, and Microsoft's documentation says "TLS 1.3 is supported starting in Windows 11 and Windows Server 2022", and of QUIC on Windows that "earlier Windows versions are missing the cryptographic APIs". A friend on Windows 10 cannot connect, and no document says so. The way out is a different MsQuic package, which is a change to ADR-005's closed list and so the owner's to make.
- **Who the friend is.** "The id is a claim, not a proof. Anyone who knows a player's id can be that player" (ADR-022 L115). That is fine on loopback and is an open door on a public port.

QUIC has run on Windows, in the play build and in CI's headless check (MN L109). It has never left `127.0.0.1`: every run so far is one process on one machine.

**Options.** (a) The owner's game hosts: a Host switch makes the in-process server listen beyond loopback, and a friend joins with a code. (b) The server becomes its own program first. (c) Same network only.
**Recommended.** (a). The join code carries the address and the fingerprint of a certificate the server keeps between starts, which is stronger than trusting whatever answers first and costs the friend one paste. For reach, an overlay network that each player installs needs no router change and keeps the port off the open internet; it is a tool beside the game, so R14 is untouched (*unsourced* judgement). Add a refusal message that names the version. Then hold one session on two machines before designing anything else for multiplayer. The first such session can use today's single Starbase and need not wait for finding 4. → Q5.

#### 4. A second player has no claim to arrive at
[C2]

"Each player's claim is a site of its own, away from other claims" (DM L136), but how a claim's place is chosen is open (DM L153) and the claim template was deferred "until a second claim is needed" (ST L224). Today every connection spawns at one fixed point for one fixed faction (`Main.cpp` L437). Four things that are built assume one claim: zones are static data shared by client and server (ADR-038 L25); the ruins are "the same for every player and fixed in code" (ADR-037 L23); "the berths are fixed points shared by every player" (ADR-024 L138); and each client lights the Starbase from its own story step.
The spacing rule is also ambiguous. Claims start "just beyond sensor range of each other", but one claim is already wider than the 24-tile sensor range, so the distance depends on whether it runs from Starbase to Starbase or from edge to edge.

**Options.** (a) The server assigns claims on a fixed grid and sends the sector's layout at join. (b) The player chooses a site. (c) Everyone shares the first claim in v1, which reverses DM L136.
**Recommended.** (a), measured from the claims' edges: about 28 tiles between edges, near 86 tiles from Starbase to Starbase by lens C's arithmetic (*derived*), with friends placed in neighbouring slots. → Q6.

### Majors: the game

#### 5. Nothing is verified by play, and fun has no test
[A4, D4, B14, D11]

The five "Done means" lists hold 42 items and none is recorded as passed. One of the 42 is about how something feels. 18 of 38 ADRs carry a note that their work was not run or seen on Windows. Those notes were true when written, in a Linux container, and nobody cleared them: CI builds with MSVC and runs the unit tests and a headless connection check on Windows (AG §6, MN L109), though no CI result was visible to this review. The owner has run the game at least five times on record. What does not exist is a dated result for any check, so nobody can say which of the 42 hold. "Tuned by feel" appears in three documents with no target, routine or record. MVP 4 was "built now, in parallel with the owner's Windows checks of MVP 3" (MM §0 item 15), so later slices were built before the lists of the earlier ones had been run.

**Options.** (a) A play gate: no new slice starts until the last one's list carries the owner's dated results. (b) Checks continue in parallel, as now. (c) Trust the tests.
**Recommended.** (a), starting with the backlog before any new feature: the owner runs the five lists on Windows in Debug and Release and dates each item pass or fail, then plays thirty minutes with no list. One play log holds the date, the build, what felt good, what felt bad and which constants moved. Each later slice adds one line to its list saying what the owner should enjoy in it. This reverses MM §0 item 15, which is the owner's dated decision, so it is a question and not a fix. → Q16.

#### 6. Ally, enemy and faction are undefined, so friends cannot be on the same side
[A5, B3, C8, E3]

In PvP "a ship can damage any ship except those of the same player" (ADR-012 L13). A faction is a colour: no rule says how a player gets one or what it grants. Sensors were built to share by faction (ADR-010), and the owner replaced that reading the next day: allies "are a smaller group the player is in, such as a fleet or a squad, not the whole faction" (DM L33), with how a group forms left open (DM L151). So two friends outside a safe zone can only shoot each other, and they share sensors under a rule that is no longer the settled one.

The lenses disagreed. B and C recommend faction as the team, the smallest build. A recommends a squad by invitation, the reading DM L33 points to. E recommends naming three relations and letting the first group be everyone on the server.
**My decision between them.** Faction as team reverses a dated answer one day old and ties a colour choice to an alliance, so two friends who picked different colours could never ally. Invitation is the right end state but needs an invite, an accept and a leave before the first session. So: adopt E's three terms now (faction is colour and story; group shares sensors and takes no damage from its members; hostile is everyone else), and for v1 keep one group per universe that every player starts in and may leave. That honours DM L33, keeps PvP possible between friends who want it, and needs no invitation screen. → Q7.

#### 7. Loss costs nothing, being destroyed is the only repair, and PvP has no object
[A6, B5, C6]

"Nothing is lost: what death costs is a question for the persistent universe" (MC L82). A Miner loses its cargo and returns free in 15 seconds with its order kept (MM L137). Hull never recharges and nothing repairs a ship, so the fastest way back to full hull is to die. Between two players there is nothing to take and nothing to defend.

**Options.** (a) As now. (b) A lost ship is replaced for ore and time, the player's own Frigate always free; hull is repaired at the player's Starbase for ore. (c) As (b), and a destroyed ship drops its cargo for whoever collects it.
**Recommended.** (b) for v1. It amends MM §0 item 9, under which a destroyed Miner "is replaced at the Starbase after a delay" at no price. Add (c)'s dropped cargo, the smallest stake a raid can have, after two friends have fought once and said what was missing. → Q8.

#### 8. Nothing says what happens to an outpost while its owner is away
[A7, B10, C3]

A disconnected player's ship "is not in the sector at all, so it cannot be attacked while its owner is away. Whether that should change is a design question" (ADR-022 L135). "Absent players' Miners stand still. Whether a player's Miners should work while they are away is a design question" (ADR-024 L148). Stations "are damaged by players and by aliens" (SS §0 item 9). Taken together, a claim's stations could be attacked while its ships are gone, and nothing says whether that is intended. With five players who are rarely online together, this rule decides most of what PvP is.

**Options.** (a) Sealed: while the owner is away the claim cannot be damaged and its Miners stand still. (b) The claim stays in the world and can be attacked. (c) Sealed, but Miners keep working, which is what an income shown per hour implies (finding 12).
**Recommended.** (a), with a short delay before a ship outside a safe zone leaves on disconnect (15 to 30 seconds), so quitting is not an escape from a fight. → Q9.

#### 9. The enemy never grows
[A9, B6]

PvE is four drones on a leash around one sentry route. Nothing adds to them, they do not damage stations (SS §0 item 9), and the aliens have six test sheets of art and no behaviour. When friends are offline, which is most of the time, this is the whole opposition.

**Options.** (a) The drones grow with the outpost: more of them, and heavier hulls, as ruins are restored. (b) Fixed, as now. (c) Bring the aliens forward.
**Recommended.** (a). It reuses what is built and ties the threat to the player's own progress. Aliens wait until v1 is finished. → Q10.

#### 10. Art and named content run far ahead of the rules
[A10, B4, B7, B11, B12, D6]

Twelve ship classes are drawn at 64 facings and three have rules; none can be acquired. 28 buildings are drawn in eight states and one, the Starbase, has a function. Four weapons are named (DM L64) and one is built. Four abilities have effect art and no rule; the radar art carries a `Jam` tag no document mentions; the Tanker "refuels" and no fuel exists. Research is named in five places with nothing to research, while `Art/Cover Art/Upgrades-Spreadsheet.aseprite` holds a drawn sheet of 56 named upgrades (as the verifier rendered it) that no document explains.
Each drawn thing reads as a promise, and each will need rules, balance, interface and a place in the economy. The risk is not the art. It is that the art decides the scope.

**Recommended.** State the v1 lists in `Design.md` and mark everything else as parked, not cut: ships Frigate, Miner and Destroyer; the laser only; the 13 ruins of the claim restored, not new buildings placed; no research; ore only. Mark in the art inventory which sheets v1 uses, and draw nothing further until a rule needs it. → Q11.

#### 11. Commanding stops at two Miners, and the camera cannot leave the Frigate
[A8, B8]

The settled core is to fly a ship "**and**" build an outpost and command fleets "in real time from it" (DM L27). The built game orders two Miners with two orders. "The camera follows the ship at every level" (DM L52), and a click reaches only what is drawn on screen (MM L151). So a player away from the claim cannot see or order anything there, and nothing says whether that is the intended tension or an oversight.

**Options.** (a) Keep the camera on the Frigate; the HUD's panels show and command the claim and the fleet from anywhere. (b) A free camera or a map view. (c) Command only what is on screen: to run the outpost, fly home.
**Recommended.** (a). It keeps the settled camera rule and matches the sample screen, where fleets and build are panels. For the first step beyond Miners, one or two escort Frigates using the `Follow` and `Attack` orders the drones already fly. → Q12.

#### 12. The sample screen shows a different game pace, and nothing says which parts are promises
[A12, B9]

The screen shows three stockpiles with income per hour, energy as a capacity, population, pause and two speed buttons, four tabs, five order buttons and four objectives at once. The game has one store counted as a total and one goal at a time. HUD §1 lists the rest as "left out, because no system exists behind them yet", which reads as "coming". Two of them cannot come: "Nothing pauses the game" in a shared universe (ST L55). Income per hour implies a game that accrues while the player is away, which is the opposite of finding 8's recommended answer.

**Recommended.** Add a third state to HUD §1's list, so each element is in, out for good, or undecided. Pause and speed are out for good. For v1 the pace is a session's: income by the minute, only while online. → Q13.

#### 13. Players cannot find or recognise each other
[A11, C9]

"There is no shared landmark: players meet in the open space between claims or by flying to one another's" (DM L136), and a neighbour is by design not visible from home. Ships have no names (HUD L39), and nothing on the HUD points at another claim. Two friends a claim apart have no way to meet except by agreeing a direction outside the game.

**Recommended.** A commander's name in the profile and on the wire; a name tag on other players' ships; markers at the minimap's edge for known claims, with name and distance. → Q14.

#### 14. The foundations still move, and each move wipes every save
[B13, C4, D8, E7]

The palette changed three times in 44 minutes; about a quarter of the 89 rows in `Design.md` §1 record a replaced answer (19 to 28, depending on how a replacement is counted); the protocol went from version 1 to 5 and the universe format from 1 to 3 in one day. Meanwhile "everything persists" (DM L29) and "There is no flag and no migration" (MM §0 item 14): "every save made before that step stops loading after it" (ADR-022 L114). There is no backup, and a lost `Profile.dat` is a lost player. The version policy is written two ways: several passages say a version "stays 1" until something ships, and the code is at 5 and 3.
None of this hurts while the owner is the only player. It turns into lost evenings the first time a friend's claim is wiped.

**Recommended.** Two rules. A short **Frozen** list in `Design.md` of things that no longer change without the owner reopening them: the palette, 64 facings, the tile, the tick, the direction numbering. And a save policy by phase: wipes are free until the first universe a friend joins; from then on an older universe must load, the game copies the universe file with a date before it opens it, and the host can bind a new profile to an existing player. → Q15.

#### 15. "Hundreds of players" cannot be checked and directs work the yardstick does not need
[C5, D5]

The target has no number, no layout, no machine and no pass mark, and every figure measured so far comes from a Linux container, not the Windows machine that will host. About 16% of the ADR text is load and scale (lens D's count). On the documents' own measurements at 400 players the tick is at its edge (a 99th percentile of 16.9 ms against a 16.7 ms tick, with Miners) and the bandwidth is past any home line: 201,682 to 506,688 bytes a second per session, which is 1.6 to 4 Mbit/s for each player and 645 Mbit/s to 1.6 Gbit/s for the host (*derived*). The owner already decided that "the load target is measured, then decided" (MN §0 item 6), and the bandwidth target waits on a Release measurement on Windows (DM L152).

**Recommended.** Keep the architecture rule, which is cheap and already paid for: the server is the authority and sends a player only what their sensors reach. For v1, name the player count the yardstick needs, 16 on the owner's machine, and make the Release measurement at that count. That fixes who must fit, not the bandwidth figure, which still follows the measurement as MN §0 item 6 says. Defer the server split, accounts and further scale work until v1 is finished. → Q17.

#### 16. A safe zone shelters a raider as well as its owner
[C7]

The zone belongs to the place, not to the player whose Starbase it surrounds: any ship inside cannot be shot, and since ADR-038 cannot shoot. A raider can strike outside the zone and step back into the victim's own zone, or into theirs, with no cost.

**Recommended.** A ship that has damaged another player's ship has no protection for 30 seconds. → Q18.

#### 17. Sound, a front door and handing a build to a friend are scheduled nowhere
[D10]

Audio appears only in two "out" lists. No start screen, settings, key help or way to type a join code exists or is planned. Nothing says how a friend gets the game. On the last point the repository's own rules add two facts: CI builds Debug only (AG §6), so the Release build a friend should be given is today built and run by nobody; and `/arch:AVX2` means a CPU older than 2013 to 2015 fails with an illegal instruction and no message (AG R16). Two more come from the ADRs: the friend needs Windows 11 (finding 3), and whether the NuGet packages' licences require a notice to ship with the game is "the owner's to settle before a release" (ADR-005 L36).

**Recommended.** One slice late in v1: about a dozen sounds through XAudio2, which is in the Windows SDK, so R14 holds; a start screen with Host, Join and volume; a zipped Release build made by the owner. Third-party sound files need the owner's approval and their licence text (AG R14). → Q19.

### Majors: the documentation

The lenses' documentation findings merged into eight Majors. The verifier reproduced their figures and rated most of them lower, and I agree with it: several were one defect counted more than once, and the proposed cure was heavier than the fault. Four remain as Majors and four are now Minors (m15 to m18). §5 holds the measurements and what to do.

#### 18. Text made stale by a later change is left in place
[E2, F1, F8, G1, G6]

When a decision changes, the new rule is written and the old text is often left as it was. Lens E counted about 70 such statements after two days.

- `Design.md` L28 settles that "inside a safe zone guns do not fire". MN L129, in a section tagged *built*, still says "A shot from a ship inside the zone does no damage", and its acceptance item at L192 still says "its own shots pass through drones". `MVP-Network.md` never mentions ADR-038.
- MF L129 gives `TURN_STEP_MS` as 45 for "one 22.5° step"; the code turns 5.625° a tick.
- Nine ADRs were amended by a later ADR and do not say so themselves (the lenses counted 10 to 14 under wider definitions). ADR-028, the change to 64 facings, names no other ADR, yet it made statements in ADR-007, ADR-011 and ADR-022 untrue.

**How much it matters** is less, per case, than the lenses rated. The rules that matter most are pinned by tests: an agent that rebuilt the old safe-zone rule from MN L129 would fail `NobodyFiresOutOfASafeZone`. The 566 test methods, named as sentences, are in effect the index of current rules that the documents lack.
The class is still a Major, for two reasons. It grows with every change. And one case got through and changed how the game plays without anyone deciding it. Drones fire when the target is "within half a facing step (±11.25°)" (MC L109, ADR-011 L18). The code derives the half step from the number of facings (`GameLogic/OrderPilot.cpp` L16), so at 64 facings the cone shrank to ±2.8°. The test computes its expected value the same way (`OrderPilotTests.cpp` L22), so nothing failed. No document records the new figure, and the client's simulated pilot still uses 11.25° (`GameApp/SimulatedPilot.cpp` L27), so two code paths now disagree.

**The mechanism**, from the verifier: two agent branches worked in parallel. ADR-028 took the protocol to version 2 through one branch while ADR-029 to ADR-031, which say it "stays 1", came through the other. Neither could see the other's text.

**Options.** (a) Annotate: a change leaves a dated note at each passage it makes stale, and an amending ADR adds one "Amended by" line to the older one. (b) Freeze each build document behind a banner once its slice is done. (c) Rewrite each built section to say what is true now.
**My decision, and where I changed it.** Lens F recommends (c); lenses E and G, and my first draft, (b). The verifier's objection to (b) holds: the build documents inherit from each other ("Everything in `MVP-Combat.md` that this file does not replace still holds", MN L13) and the tuning headers cite their sections as the source, so a frozen document would still be a live source of rules. (c) is seven large diffs and a further copy to keep true. (a) collides with nothing and is what the corpus already does well in places (MC L20, ST L95, ADR-033 L101). So: (a), as three habits. The commit that changes a rule or a constant searches `Design/` for it and notes each hit. An amending ADR back-points. A number the owner tunes is pinned in a test by a literal, so a change that derives it differently fails. One slice open at a time (Q16) removes the mechanism. (b) becomes right when the "still holds" chain is longer than a reader can follow; I would look again at the fifth build document. → Q23, Q20.

#### 19. The record grows faster than one person can read it
[F3, D7]

`Design/` grew from 7 KB to 582 KB in 41 hours: about 97,000 words, 146 KB and 9.5 ADRs per build. About 9% of the bytes are the owner's own decisions. ADRs written on the second day average 12.4 KB, 2.3 times the first day's. Reading every word once would take about three and a quarter hours per working day at 250 words a minute (*unsourced* reading speed), before code and before playing.
That the owner's review is over capacity is an inference, not a measurement: the repository does not record what the owner reads, and 34 of the 101 commits that touch `Design/` carry the owner's name. What is measured is the ratio, and it only goes one way. Text nobody has read still becomes authority for the next agent, and hours spent reading it come out of the playing the yardstick depends on.

**Recommended.** Decide what the owner reads (Q25) and shape the rest to that. Each PR description opens with a block for the owner: decisions changed, questions opened and closed, what to look at on your machine. From the next ADR the decision part comes first and stays within 8 KB, with measurements and verification below. → Q25.

#### 20. `Design.md` carries the rules, the art record and its own history
[F7]

45% of `Design.md` (18 KB, 27 rows) is the art production record. Between 26 and 30 of its 89 rows carry the history of earlier readings inside the cell. Eight rows exceed 1,000 characters, so a one-clause change shows as a 2 KB line: across 63 commits a diff of this file showed a median of three times the characters that changed. The rules of play are 8 rows. At 8.4 KB of growth per build it is about 91 KB by the tenth build (*projected*). It is the owner's own document and the one every task is sent to.

**Options.** (a) Move the art rows to a `Design/Art.md`. That is not the pure move lens F called it: AG L7 names `Design.md` as where settled decisions are, and the tools cite its art rows by name (`Tools/BakeSprites.py` L55 and L71, `Tools/ArtGen/Vga.lua` L1, `Tools/ArtGen/Hud.py` L124) while CI's sprite job cites the file for the art conventions (`.github/workflows/build.yml` L268). No check would catch a citation left behind. (b) Leave the file whole and stop the growth: from now on a changed row holds the current rule and its date, and the reason and the earlier reading go to the ADR and to git. Existing rows are trimmed only when next edited.
**Recommended.** (b) now. (a) when the file passes a size the owner names, with the citations moved in the same change. → Q24.

#### 21. What the owner has seen cannot be read anywhere
[F9, E9, G2, D12]

Whether something is built, whether the owner has run it, and whether it was built to a rule since replaced are spread over status paragraphs, section tags, ADR status lines and one sentence of `Design.md`. "Built" is used for things nobody has seen running. Status lines go stale: `Story.md` L3 says "Nothing here is built" and its own §7 marks four items *Built*. The tag *proposed* carries two meanings, who decided (HUD L7) and whether it is built yet (MF L8). The verifier called this the documentation finding closest to the yardstick, and I agree: it is the paper side of finding 5.

**Recommended.** Tick the "Done means" lists in place, each item with a date and a commit, which collides with nothing and which AG §3 already asks for in spirit ("Report what you actually did"). Add one status word, *seen*, with its date, so *built* stops covering both. A single table of the game's state is worth having later (§5.5), not now. → Q16.

### Minors

| # | Finding | From | Proposed fix | Question |
|---|---|---|---|---|
| m1 | Each claim has "its own belt", but any player's Miners may cut it (ADR-029 L123) | A13 | Allow it and write it down; it is the first reason to visit a neighbour | Q21 |
| m2 | The mouse wheel is never taught. The belt chapter 3 asks the player to click is off screen at zoom 1.0 from the arrival points (*derived*), though usually in view by the time chapter 2 has been flown | A14 | One hint line in the chapter's text | none |
| m3 | Sectors have no purpose, no destination and no rule for whether Miners or escorts follow a jump | C10, D9 | Leave out of v1; decide with the aliens | Q11 |
| m4 | The ALPN string is still `interstellar-outpost/1` at protocol version 5; a wrong build is told only that the connection closed. The version policy is written two ways | C11, E7 | Part of finding 3: a refusal that names the version | none |
| m5 | Many hex colours in the top-level documents are no longer palette colours (105 of 155 by lens F's count, not re-run by the verifier), left under a blanket note (DM L97) that misses `MVP-Network.md` | E5, F11 | Convert in place by script from the mapping in `Tools/ArtGen/Vga.lua` | none |
| m6 | An ADR records a build step of several decisions, up to 28 KB; a clause is amended in one of five ways | F12, E6, G4 | Number the decisions inside a new ADR; one amendment convention. Not "the higher number wins": ADR-029 to 031 were written before ADR-028 | none |
| m7 | DM L121 says the HUD is "Display only"; HUD L28 and DM L128 give two exceptions | E8 | Fix in passing | none |
| m8 | Five section references resolve to the wrong item. `Tools/ArtGen/Hud.py` L124 cites a `Design.md` row by a name it no longer has | E12, V2 | Fix in passing | none |
| m9 | Figures restated in prose have no owner: the ship record is "about 25 bytes" in two documents and 30 in code; four different sprite counts | G3, F10 | A document names the constant; where it gives a value it gives it once | none |
| m10 | Three ADRs were renumbered, one of them twice, after two branches took the same number | F13 | One slice open at a time (Q16); a merged ADR is never renumbered | none |
| m11 | A number "tuned by feel" has three statuses at once: the safe zone's 12 tiles is open in `Design.md`, settled "for now" in a build document, and fixed in code and three tests | F14 | A status *tunable*: the owner's number, named by its constant | Q26 |
| m12 | `Art/Icons/Icon-ShipClass.aseprite` has overlapping tags, against DM L67, and the CI sprite check passes it | G5 | Fix in the generator, `Tools/ArtGen/Icons.lua` | none |
| m13 | The Electronic Warfare radar art has a `Jam` tag no document mentions | B11 | Park with the class (finding 10) | none |
| m14 | `Art/Cover Art/Upgrades-Spreadsheet.aseprite` holds 56 named upgrades and no document says what it is for, or whether it is the owner's own | V1 | The owner says; if it is the research list, name it in `Design.md` | Q21 |
| m15 | AG L7 says the owner's decisions are in `Design.md` "and nowhere else"; MF L7 says game-wide decisions are "also" there, and six documents carry 67 numbered §0 items. Three game-wide ones have no row: ramming does damage, Miners of different players do not ram, the minimap shows the whole belt | E1, F2 | One clause in AG L7 to match MF L7, and three rows | Q22 |
| m16 | `Design.md` §2 lists five open groups. Six of the twelve decisions that block most are not on it, and about nine questions for the owner sit only in ADRs' "Left open" sections (74 bullets in 22 ADRs) | B15, E10, F4 | Add them to §2; §6 of this report is the list | none |
| m17 | Nothing maps the documents, and no check reads `Design/`. A search reaches the authoritative line in one or two steps and returns stale lines with the same weight | F5, F6 | §5.5, later | none |
| m18 | Terms with two meanings. The Starbase has had no *deck* since 2026-12-13, yet zones are measured "from its starbase's deck" (DM L141, L150). *Sector*, *field* and *claim* overlap. *Owner* is the developer in `AGENTS.md` and a player in the rules | E4, E11 | Correct "deck"; settle the claim's measure with Q6 | Q6 |

---

## 5. Documentation: is the way it is written sustainable?

**Short answer.** For the next few builds, yes, with a handful of cheap habits. At the growth measured here, not as far as ten builds without a change of structure. The habits are worth starting now. The change of structure is not: it would cost the owner more reading in the weeks when the owner's time should go to playing, and the verifier showed that the heavier proposal touches more of the owner's own rules than its author said.

### 5.1 Measurements

Reproduced by the verifier unless marked.

| Measure | Value |
|---|---|
| Size of `Design/` | 582,459 bytes, about 97,000 words, 46 Markdown files (8 documents, 38 ADRs) |
| Growth | From 7,009 bytes in 41.3 hours: about 291 KB and 19 ADRs per working day, 146 KB and 9.5 ADRs per build |
| ADR size | Mean 9.7 KB, median 6.9 KB, largest 28 KB; ADR-001 to 015 average 5.5 KB, ADR-016 to 038 average 12.4 KB |
| Share that is the owner's decisions | About 9% of bytes; the rules of play are 8 rows |
| `Design.md` | 40.5 KB, 89 rows; 45% is the art record; 26 to 30 rows carry history; 8 rows over 1,000 characters; 64 commits in two days |
| What a diff shows | `Design.md`: a median of 3.0 times the characters that changed (lens F; not re-run) |
| Owner's decisions outside `Design.md` | 67 numbered §0 items in six documents |
| Open questions | 5 groups in `Design.md` §2; 74 "Left open" bullets in 22 ADRs, of which 8 to 14 are answered in place |
| Contradictions between documents | 18 listed by lens E; the verifier confirmed 10, narrowed 5, refuted 2 and found 1 already recorded |
| Stale statements not marked as such | About 70 (lens E; a floor, not re-counted) |
| ADR amendments with no trace in the older ADR | 9 declared pairs; 10 to 14 under the lenses' wider definitions |
| References that resolve | 227 links, 662 ADR mentions, 126 explicit section references: none broken |
| Documents against code | 40 statements sampled by a fixed rule: 36 match, 4 stale, none ahead of the code. The verifier re-checked 23 of the 40 and agreed on all |
| Tests | 566 test methods in 73 classes, named as sentences |
| Places one decision lives | Firing in a safe zone: 19 files mention it; the answer is at DM L28, one search away; MN L129, MN L192 and ADR-017 hold the old rule with no pointer |

### 5.2 Diagnosis

A built rule exists in four written forms: a row in `Design.md`, a section in a build document, an ADR, and a constant with a comment. A change reliably updates the first and the last, usually adds a new ADR, and often leaves the other two as they were. Three things make that worse than it need be:

- **A chain of inheritance.** Each build document says that everything in the earlier ones that it does not replace still holds. To know the combat rules a reader applies four documents in order. At four that works. It will not at ten.
- **Two branches at once.** Much of the measured drift, the renumbered ADRs and the two version policies come from two agent branches writing at the same time, each blind to the other's text. Any remedy that adds a shared numbered list or a single hand-kept file adds a place for them to collide. A note at the passage does not.
- **"Built" before "seen".** The documents say honestly what was not run. Nothing gathers those statements, so nobody can see how long the queue is.

What limits the damage: the documents and the code agree (90% of the sample, none ahead of the code), and the tests hold the rules that matter. The cost of stale text falls on the next reader who picks a file by its name, and the one case that got past the tests is the one whose test computed its answer the way the code did (finding 18).

### 5.3 Projection

Extrapolated from two days; read it as direction, not forecast.

- **Size.** At the same bytes per build, ten builds is about 1.5 MB and 95 ADRs.
- **The agent's context.** `Design/` with `AGENTS.md` is 614 KB, about three quarters of a 200,000-token window at four bytes a token (both *unsourced* rules of thumb). Reading the whole design stops being possible at about the sixth build. Lens F concluded that single tasks would outgrow a window soon after; the verifier showed that rests on reading whole files, and that a search reaches the authoritative line in one or two steps. What does not shrink with search is the number of stale lines it returns beside the true one.
- **The owner's reading.** If the owner means to read all of it, the rate is already past what a working day allows (finding 19). At ten builds the record is about 250,000 words.
- **What gives first.** Not the links and not the code. The owner's attention, and the trust an agent can place in a file it opened by name.

### 5.4 Now: six things, no new files, no new checker

None of these needs a decision except N4 and the last habit in N6 (Q22 and Q24), and together they cost the owner minutes.

| | What | Removes |
|---|---|---|
| N1 | Correct the contradictions already found: MN L129, L132 and L192; MF L119, L129, L319 and L323; ST L3; DM L121, L141 and L150; a note on the cone at MC L109 and ADR-011 L18; the citation at the head of `GameCommon/SafeZones.h` | The known traps |
| N2 | One "Amended by" line in each of the nine older ADRs, and a note in ADR-007, ADR-011 and ADR-022 for the change to 64 facings | Finding 18, for what exists |
| N3 | Add the owner's open questions to `Design.md` §2, from §6 of this report | m16 |
| N4 | One clause in AG L7 to match MF L7, and three rows for the game-wide items that have none | m15; needs Q22 |
| N5 | Tick the "Done means" lists in place as the owner runs them, with date and commit | Finding 21 |
| N6 | Habits from the next change on: the commit that changes a rule notes every passage it makes stale; an owner's block opens each PR description; a new ADR puts its decisions first, within 8 KB; a number the owner tunes is pinned in a test by a literal; a changed row of `Design.md` holds the current rule and its date only | Findings 18, 19, 20 going forward |

### 5.5 Later, on a trigger: a change of structure

Do this when one of three things happens: `Design/` passes 1 MB; a fifth build document is started; or a stale passage causes a wrong build that the tests did not catch, for the second time.

The target, trimmed from lens F's proposal:

| Document | Holds | Note on cost |
|---|---|---|
| `Design/README.md` (new) | A map: per system, its `Design.md` rows, its document, the ADRs in force, its tuning header. A table of what is built and what the owner has seen. A glossary | Hand-kept, so it can go stale like any status line; keep it to one row per system |
| `Design/Design.md` | The owner's decisions about the game: one row each, the current rule and its date | Moving the art rows out changes what AG L7 points at and breaks citations by row name in the tools (finding 20). The owner's call |
| Build documents | A plan until its slice is accepted, then either frozen or rewritten | Either choice breaks the "still holds" chain, which is the point; the lasting rules need a home first |
| `ADR/` | Dated records with a header that links amendments both ways | A header check cannot see an ADR that changes others without naming them, as ADR-028 did |
| `Build/CheckDesignDocs.py` (new) | Checks for links, ADR back-links and the status table | A fourth checker changes AG L140 ("one of those two scripts"), AG §6's list of three and the PR template that mirrors AG §7. The owner's files |

Lens F's full version adds an id on every row and every question, a history file, size budgets and checks for constants and palette colours, in twelve steps. The verifier counted about 21 pull requests for it, against 17 merged since the restart. Each part is sound and none is needed yet. Its text and the prototype scripts for the checks are in the session's scratchpad (§8.7).

---

## 6. The owner's decisions

26 questions, in the order the answers depend on each other. Each has lettered options, my recommendation in bold, and a draft row for `Design.md` §1 that applies only if the recommended option is taken. An answer can be as short as "Q3 a".
Q1 to Q6 unblock everything else. Q7 to Q21 shape the first finished version. Q22 to Q26 are about the documents.

### A. Decisions that unblock

**Q1. What is the first finished version?** (finding 1)
(a) **F1: reclaim the claim, with friends.** One sector; ore; three ship classes; the claim's ruins restored; drones that grow. (b) F2: the sample screen made true in one sector, adding more stores, building, research and fleets. (c) F3: the settled design entire, with sectors, aliens and all twelve classes.
*Draft row:* Finished, v1 | **The claim is reclaimed, with friends.** The game is finished when the owner and at least two friends have played four weekly sessions in a row on one universe that was never wiped, and each has reclaimed a claim. Everything not needed for that is parked.

**Q2. What does a player work towards after the tutorial?** (finding 1) Waits on Q1.
(a) **A finite goal, then free play:** restore every ruin on the claim; the Steward marks the end; the universe stays open. (b) No ending: a sandbox. (c) Story chapters 4 to 6 as the arc.
*Draft row:* The goal | **Reclaim the claim.** After chapter 3 the standing goal is to restore the claim's ruins. When the last is lit the claim is reclaimed; play continues.

**Q3. What does ore buy first?** (finding 2) Waits on Q1.
(a) **Restoring the claim's ruins, and Miner slots 3 and 4.** (b) Ships first. (c) Both in one slice.
With (a) a second choice follows: which three restored buildings do something the player feels, and what. Prices should wait for Q8 and Q10, because until a lost Miner costs ore and the drones grow, ore arrives with nobody playing (finding 2).
*Draft row:* Spending | **Ore restores the claim.** Each ruin has a price in ore and is restored at once when paid. A third and fourth Miner are bought the same way. Prices are tuned by play.

**Q4. Which stores exist in v1?** (findings 2, 12) Waits on Q1.
(a) **Ore only.** (b) Ore, and power as a capacity that restored buildings add to and use. (c) The sample screen's five.
*Draft row:* Resources, v1 | **Ore only.** Other stores wait until v1 is finished.

**Q5. How does a friend join?** (finding 3)
(a) **The owner's game hosts.** A Host switch lets the server inside the game listen beyond this machine; a friend pastes a join code that carries the address and the fingerprint of a certificate the server keeps between starts. (b) The server becomes its own program first. (c) Same network only, for now.
Two more choices follow. How the packets arrive: (i) **an overlay network each player installs**; (ii) a forwarded UDP port on the owner's router; (iii) a rented Windows machine. Which Windows a friend needs: (i) **Windows 11, said plainly on the start screen**; (ii) another MsQuic package that runs on Windows 10, which changes ADR-005's list.
*Draft row:* Joining | **The owner's game hosts, and a friend joins with a code.** The code carries the server's address and its certificate's fingerprint. A client of another version is refused with a message that names both versions.

**Q6. Where does a second player's claim go?** (finding 4)
(a) **The server assigns the next free slot on a fixed grid**, friends side by side; spacing is measured between the claims' edges. (b) The player chooses a site. (c) Everyone shares the first claim in v1, which reverses the Claims row of 2026-12-13.
*Draft row:* Claims, placement | **The server places each new claim on a grid**, the next free slot beside the last. "Just beyond sensor range" is measured between the claims' edges and starts at 28 tiles, tuned by feel.

### B. Decisions that shape v1

**Q7. Who is an ally?** (finding 6)
(a) A squad by invitation. (b) The faction is the team, which reverses the Sensors row of 2026-12-13. (c) **One group per universe that every player starts in and may leave**; invitation comes later.
*Draft row:* Allies | **A group shares sensors and its members' weapons do not damage each other.** Everyone outside it is hostile outside a safe zone. A faction is a colour and a story, not an alliance. In v1 a universe has one group; every player starts in it and may leave it.

**Q8. What does losing a ship cost, and how is one repaired?** (finding 7) Waits on Q3. Option (b) amends `MVP-Mining.md` §0 item 9.
(a) Nothing, as now. (b) **A lost ship is replaced for ore and time; the player's own Frigate is always free. Hull is repaired at the player's own Starbase for ore.** (c) As (b), and a destroyed ship drops its cargo.
*Draft row:* Loss and repair | **A lost Miner or escort is bought again; the player's Frigate always returns free.** Hull is repaired at the player's own Starbase for ore, and no longer by being destroyed.

**Q9. What happens to a claim while its owner is away?** (finding 8)
(a) **Sealed:** it cannot be damaged, its ships are out of the sector and its Miners stand still. A ship outside a safe zone stays for 15 to 30 seconds after a disconnect. (b) It stays in the world and can be attacked. (c) Sealed, and the Miners keep working.
*Draft row:* Absence | **An absent player's claim cannot be damaged and earns nothing.** A ship outside a safe zone remains for a short time after its player disconnects.

**Q10. Does the enemy grow?** (finding 9) Waits on Q3.
(a) **Yes, with the outpost:** more drones and heavier hulls as ruins are restored. (b) No. (c) Bring the aliens forward.
*Draft row:* Drones | **The sentries grow with the claim they watch.**

**Q11. What is in v1, and what is parked?** (finding 10, m3) Waits on Q1.
(a) **Ships: Frigate, Miner, Destroyer. Weapons: the laser. No research. One sector, no FTL. No aliens.** Everything else is parked, and its art is kept. (b) A longer list of the owner's.
*Draft row:* Scope, v1 | as (a), with "parked, not cut" for the nine other classes, three weapons, research, sectors and aliens.

**Q12. How does a player command what the camera does not show?** (finding 11)
(a) **The camera stays on the Frigate; HUD panels show and order the claim and the fleet from anywhere.** (b) A free camera or a map view. (c) Only what is on screen can be ordered.
*Draft row:* Command at a distance | **The claim and the fleet are commanded from HUD panels wherever the Frigate is.** The camera still follows the ship.

**Q13. Which parts of the sample screen are promises, and what is the pace?** (finding 12)
For each element: in v1, later, or never. My reading: **never** for pause and game speed; **later** for the extra stores, population, research and logistics tabs and ship names; **in v1** for a claim panel in place of the build tab, and move and attack buttons for escorts.
Pace: (a) **a session's: income by the minute, only while online.** (b) An hourly game that accrues while away.
*Draft row:* Pace | **Income is earned while playing.** The sample screen's hourly figures are style, not a rule. Nothing pauses a shared universe.

**Q14. How do players find and recognise each other?** (finding 13)
(a) **A commander's name; a name tag on other players' ships; markers at the minimap's edge for known claims, with distance.** (b) Names only. (c) Nothing: finding a neighbour is part of the game.
*Draft row:* Finding each other | as (a).

**Q15. What is frozen, and from when must an old universe load?** (finding 14)
Frozen: (a) **the palette, 64 facings, the tile, the tick and the direction numbering change only if the owner reopens them.** (b) Nothing is frozen yet.
Saves: (a) **Wipes are free until the first universe a friend joins. From then on an older universe must load, and the game keeps a dated copy before opening one.** (b) Wipes stay free until v1 is finished. (c) Migration from now on.
*Draft row:* Saves | as (a), replacing "no migration" from that universe on.

**Q16. When is a slice "built", and may the next one start before you have run it?** (findings 5, 21)
(a) **A slice is "built" on merge and "seen" when you have run its list and dated the items. No new slice starts while the last is unseen, and one slice is open at a time.** This reverses `MVP-Mining.md` §0 item 15. (b) As now: slices may overlap and the note "not yet run" is enough.
*Draft row:* Seen before next | **A slice is seen when the owner has run its "Done means" list and dated each item.** The next slice starts after that, and one slice is open at a time.

**Q17. What is the scale target for v1?** (finding 15)
(a) **16 players on the owner's machine is who must fit in v1; the Release measurement on Windows is made at that count, and the bandwidth figure follows it as `MVP-Network.md` §0 item 6 says. "Hundreds" stays as a rule of architecture: the server is the authority and sends a player only what their sensors reach.** (b) Keep "hundreds" as the target and give it a number, a layout and a pass mark.
*Draft row:* Scale, v1 | as (a).

**Q18. May a raider shelter in a safe zone?** (finding 16)
(a) **No: a ship that has damaged another player's ship has no protection for 30 seconds.** (b) Yes, as now. (c) A safe zone protects only its owner and their group.
*Draft row:* Safe zone, after a fight | as (a).

**Q19. Sound and a front door?** (finding 17)
(a) **In v1, late:** about a dozen sounds through XAudio2; a start screen with Host, Join and volume; a Release build the owner makes for friends. (b) After v1.
The sounds themselves: (i) made by the owner or generated; (ii) third-party, each needing approval and its licence text.

**Q20. How wide is a drone's firing cone?** (finding 18)
It was ±11.25° by decision and became ±2.8° as a side effect of the change to 64 facings. (a) ±11.25°, restored. (b) ±2.8°, kept and written down. (c) **Decide after playing against them; until then write down that it is ±2.8°.**

**Q21. Two small rulings.** (m1, m14)
May another player's Miners cut your belt? **Yes.** What is `Art/Cover Art/Upgrades-Spreadsheet.aseprite`, with its 56 named upgrades: your research list, or art that came with a pack? No recommendation; only you know.

### C. The documents

**Q22. Where is a decision of yours on record?** (m15)
(a) Only in `Design.md`; every §0 item becomes a row. (b) **As `MVP-Flight.md` L7 already says: game-wide decisions in `Design.md`, a slice's own in its §0. `AGENTS.md` L7 gains one clause to say so, and the three game-wide items without a row get one.** (c) As now, with the two sentences left to disagree.

**Q23. After a slice is built, what is its build document?** (finding 18)
(a) Rewritten to describe the system as it is, and kept current. (b) Frozen behind a banner; the ADRs, `Design.md` and the code are the specification. (c) **The plan as written, with a dated note at each passage a later change makes stale, added in the commit that makes it so.** Look again at (b) when a fifth build document is started.

**Q24. What does a row of `Design.md` hold, and does the art record stay in the file?** (finding 20)
Old wording: (a) **from now on the row holds the current rule and its date, and the earlier reading is in git and the ADR; existing rows are trimmed only when next edited.** (b) One line in a history file. (c) It stays in the row, as now.
The art record: (a) **stays for now.** (b) Moves to `Design/Art.md`, with `AGENTS.md` L7 and the tools' citations changed in the same commit.

**Q25. How much design text do you mean to read?** (finding 19)
(a) All of it, as now. (b) **`Design.md` and the owner's block of each PR; the rest is for agents and for the record.** (c) A fixed amount per day that agents must fit.

**Q26. Who changes a number that is "tuned by feel"?** (m11)
(a) **Only you, in the tuning header; documents name the constant and say what it is for; an agent does not change it unasked.** (b) An agent may propose a change in a PR with its reason. (c) It is settled like any other decision.

---

## 7. A route to finished

Three finish lines, from lens D, and what each parks. "Parked" means kept in the design and its art, and not built before the line is crossed.

| | F1: reclaim the claim, with friends | F2: the sample screen made true, in one sector | F3: the settled design entire |
|---|---|---|---|
| The player's arc | Tutorial, restore the claim's 13 ruins, defend Miners against drones that grow, meet and fight or help neighbours | F1, then more stores, new buildings placed, research, named fleets | F2, then other sectors by FTL, aliens, colonies |
| Ships | Frigate, Miner, Destroyer | Four to six classes | All twelve |
| Weapons | Laser | Laser and one more | All four, and the abilities |
| Players | The owner and a few friends, hosted from the owner's game | The same | Hundreds, on a server of its own, with accounts |
| Parks | Nine classes, three weapons, abilities, research, extra stores, new buildings, sectors, aliens, the server split, accounts, scale | Sectors, aliens, the server split, accounts, scale, half the classes | Nothing |
| Slices beyond today (estimates: F1 mine, the others lens D's) | Four, then tuning | F1 and four more | F2 and five more large ones |

**Recommended: F1 as the first finish line, and F2 as the next one only after F1 has been played.** F2 and F3 are not rejected by this. They are what comes after a game exists that friends have played, and the order matters because each later system will then be judged against sessions instead of against a picture. As the first line, F3 has the outcome I would bet against for one developer (*unsourced* judgement): it has no point at which the game is known to be fun before most of the work is spent.

### The route to F1

Each of P1 to P4 is, by my estimate, a slice of the size of MVP 3 or MVP 4.

| Phase | What | Done when |
|---|---|---|
| **P0 Seen** | No features. The owner runs the five "Done means" lists and chapters 1 to 3 on Windows, in Debug and in Release, and dates each item. Then thirty minutes of play with no list. The play log starts. The "now" list of §5.4 runs alongside and costs the owner minutes | Every list is dated; what failed is fixed and seen |
| **P1 Two machines** | Host switch; a certificate that lasts; the join code; a refusal that names the version. Both players use today's one Starbase | A friend has played an hour from another machine, and what they said is in the play log |
| **P2 Ore buys** | Station state on the server, held per claim with an owner from the start; restoring ruins; Miner slots 3 and 4; repair at the Starbase; what a lost ship costs; the reclaimed ending | In one session the owner chose between purchases and ran short of ore at least once |
| **P3 Two claims** | The claim template; grid placement; the sector's layout sent at join; zones, berths, drones and belt per claim; names and minimap markers; the group rule. The save policy switches on: this universe must load in every later build | Two friends each hold a claim and found each other without help from outside the game |
| **P4 Stakes and a front door** | Drones that grow; one or two escorts; the raider and absence rules; sound; the start screen; a Release build handed over | A universe has survived two sessions and a new build |
| **P5 Four sessions** | Tuning only | Q1's definition is met |

**Where this order differs from the lenses, and why.**
Lens D joins the friend and the second claim in one phase, and lens A would let the friend wait until ore buys something. I put the two-machine session first and alone. It is the largest technical unknown left for the yardstick, since nothing has yet crossed a real network, while the ore sink is a design decision with little technical risk. It also needs no claim work, because two profiles can share today's Starbase. And a friend's first hour, even with a few minutes of game in it, is the first evidence about fun that does not come from the owner. Lens A's objection is fair: it spends a first impression on an unfinished loop. A friend who is told it is a test is the answer to that.
Lens D buys ships before ruins. I put ruins first for the reasons in finding 2.
The verifier named two costs of this order, and both are real. While guests share the one Starbase, DM L136 is not met, and they share one belt: four Miners want about 940 ore a minute from a belt that refills about 600. And the ruins are "the same for every player and fixed in code" (ADR-037 L23), so between P2 and P3 only the owner has ruins to restore. I accept both: P1's shared Starbase is a network test, P2 is judged by the owner alone, and the friend's second session waits for P3. Lens D's order, claims before ore, avoids them and leaves the loop open one slice longer.

### What would most likely have gone wrong, if in a year this is not finished

Lens D's pre-mortem, in its order of likelihood, with which condition of §1 answers each:

1. **No finish line was ever set**, so every system stayed in scope. (Condition 1.)
2. **The loop was never closed**: mining stayed the whole game while foundations improved. (Condition 3.)
3. **Built outran seen**: slices stacked on unverified slices until a defect in the first cost a rebuild of the fourth. (Condition 2.)
4. **No friend ever joined**, so multiplayer was designed entirely from one seat. (Condition 3.)
5. **The foundations kept moving and the documents stopped being true**, and agents built from stale text. (Condition 4.)

---

## 8. Appendix: method, coverage and limits

### 8.1 Method

The review ran in four phases, all on one model at the owner's choice, with the lead deciding what entered this report.

| Phase | Who | What |
|---|---|---|
| 0 Orientation | Lead | Measured the corpus; read `Design.md` in full, the outline and status of every other document, every ADR's status line, and both images |
| 1 Extraction | X1 to X4 | Read every document and ADR in full and wrote four ledgers: 986 decisions, 262 open items, 279 "built" claims, 202 precedence statements. The ledgers were an index for the lenses and are never cited as evidence |
| 2 Lenses | A to G | Seven reviews, each from the sources: player experience, systems and economy, universe and multiplayer, scope and feasibility, consistency, documentation, drift against code and art |
| 3 Verification | V1, V2 | Tried to refute the findings: re-derived figures, re-ran counts, opened quoted lines |
| 4 Synthesis | Lead | Read all seven findings files and both verifications; opened the source of each Blocker; merged, decided between lenses, wrote this report |

The yardstick, the evidence rule and the model choice were the owner's answers before the run. Git history before 2026-12-12 belongs to a different game and was not used.

### 8.2 Coverage

Every Markdown file under `Design/` was read in full by an extractor, and most by one or more lenses as well.

| Files | Read in full by | Also read, in full or in part, by |
|---|---|---|
| `Design.md` | X1 | Lead, A, B, C, D, E, F in full; G in sections |
| `Story.md`, `StationStates.md`, `HUD.md` | X1 | B, E, F in full; A, C, D in full or in part; G in sections |
| `MVP-Flight.md`, `MVP-Combat.md`, `MVP-Network.md`, `MVP-Mining.md` | X2 | E, F in full; A, B, C in full or in part; D the opening and "Done means" of each; G in sections |
| ADR-001 to ADR-021 | X3 | 12 of the 21 again in full by a lens (006, 007, 008, 010, 011, 012, 015, 016, 017, 018, 019, 020); the rest in part or by search |
| ADR-022 to ADR-038 | X4 | 11 of the 17 again in full by a lens (022, 025, 026, 028, 032, 033, 034, 035, 036, 037, 038); the rest in part or by search |
| `Reference/Sample-Screen.png` | Lead (viewed) | A, B, C, D (viewed) |
| `Reference/Faction-Ramps.png` | Lead (viewed) | Nobody else |
| `AGENTS.md` | Lead | D, E, F |

Outside `Design/`, read only to test what the documents say: the tuning and protocol headers in `GameCommon/`, parts of `GameLogic/` and `GameApp/`, `Main.cpp`, the QUIC listener and API files, `Tools/BakeSprites.py` and `Tools/ArtGen/`, and the header, tags and slices of all 84 `.aseprite` files (lens G).

### 8.3 The drift sample

Lens G drew 40 statements by a rule fixed before looking: 12 "built" claims, 12 figures and 6 art statements taken from the documents, and 10 code constants traced back to the documents.

| Class | Sampled | Match | Stale | Document ahead of code |
|---|---|---|---|---|
| "Built" claims | 12 | 11 | 1 | 0 |
| Figures | 12 | 10 | 2 | 0 |
| Art statements | 6 | 5 | 1 | 0 |
| Code back to documents | 10 | 10 | 0 | 0 |
| **All** | **40** | **36** | **4** | **0** |

The four stale statements: `MVP-Flight.md` §7 ("no blending", and a shader path that has moved); MF L129 (`TURN_STEP_MS` 45); ADR-010 L14 ("8 bytes", now 12); MC L18 ("all 16 facings").
A census beside the sample: 109 numeric statements name 87 constants and one is stale; 54 of 159 constants in the headers are named nowhere in `Design/`.
The verifier re-checked 23 of the 40 rows, including all four stale ones, and disagreed with none.

### 8.4 Verification

Verifier V1 took lenses A to D (52 findings) and V2 took lenses E to G (32 findings and 18 contradiction rows). Each ran a mechanical check that every quotation stands at or near its cited line, re-derived the figures, and read the sources of whatever it doubted. V1 found no fabricated quotation. V2 found, in about 600 quoted pieces, one paraphrase inside quote marks, two line numbers off by one and five slips in counts.

| # | Finding | Lens findings and verdicts | Carried as |
|---|---|---|---|
| 1 | No definition of finished | A2, B2, D1 confirmed | Blocker |
| 2 | Ore has no sink | A1, B1, D2 known: the gap is listed open at DM L154 | Blocker, for what waits on it; the dependency trace, the income figure and the idle-income caution are new |
| 3 | A second person cannot join | A3, C1, D3 confirmed; C11 restated: QUIC has run on Windows, never beyond loopback | Blocker, with the Windows 11 point added by V1 and checked by the lead |
| 4 | No claim for a second player | C2 restated: it blocks a claim per player, not a first session on two machines | Blocker for v1; not for phase P1 |
| 5 | Nothing verified by play | A4, D4, B14, D11 confirmed; V1: the "not run on Windows" notes are stale after CI | Major, restated |
| 6 | Ally, enemy, faction | A5, B3, C8 confirmed; E3 restated: the built rule is itself an answer, by player id | Major |
| 7 | Loss, repair, PvP's object | A6, B5, C6 confirmed | Major |
| 8 | An outpost while its owner is away | A7, B10, C3 confirmed | Major |
| 9 | The enemy never grows | A9, B6 confirmed | Major |
| 10 | Art ahead of rules | A10, B7, B11, D6 confirmed; B4 restated on one detail; B12 known (the research tree is open at DM L154) | Major |
| 11 | Command and the camera | A8, B8 confirmed | Major |
| 12 | The sample screen's pace and promises | A12, B9 confirmed | Major |
| 13 | Finding each other | A11, C9 confirmed | Major |
| 14 | Foundations move, saves die | B13, C4 confirmed; D8 restated on one commit time; E7 confirmed | Major |
| 15 | "Hundreds of players" | C5, D5 confirmed, arithmetic reproduced | Major |
| 16 | A raider in a safe zone | C7 confirmed against `CanDamage` in `GameLogic/Combat.cpp` | Major |
| 17 | Sound, front door, hand-over | D10 confirmed | Major |
| 18 | Stale text left in place | E2, F1, F8, G6 confirmed, severity overstated per case; G1 confirmed | Major as a class |
| 19 | The record against one reader | F3 restated: figures reproduce, "outruns the owner" is an inference; D7 confirmed | Major, stated as an inference |
| 20 | `Design.md`'s three jobs | F7 confirmed, with an owner's decision hidden in the remedy | Major; remedy changed |
| 21 | What the owner has seen | F9 restated: one count not reproducible; E9 restated; G2, D12 confirmed | Major; the count dropped |
| m15 | Where decisions are on record | E1, F2 restated: MF L7 already states the convention | Minor (two lenses said Major) |
| m16 | Open questions | F4 confirmed as Minor; E10, B15 confirmed | Minor (one lens said Major) |
| m17 | No map, no check | F5, F6 restated: a missing remedy, and reading sets assumed whole files | Minor (one lens said Major) |
| m18 | Terms | E4 restated: Minor while there is one claim; E11 confirmed | Minor (one lens said Major) |
| other Minors | m1 to m14 | A13, A14 restated; C10, B15, E5, E6, E10, E12, F10, F12, F13, F14, G3, G5 confirmed; E8, G4 restated; F11 not re-checked | Minor |

### 8.5 Findings refuted, restated or already known

**Refuted, and not carried.**
- Contradiction row C7: "mining rigs sit at the belts' edges" (DM L86) against "the mining rig stays scenery" (MM L24). The two are compatible, and `MVP-Mining.md` L65 lists the rig as a delivery point under what is out.
- Contradiction row C14: a checkpoint "on every exit" (MM L85) against the settled minimum "on a clean exit" (MM L29). The first includes the second.

**Already known to the documents.**
- That ore has nothing to buy (DM L154), and that research has no tree (DM L154). The first is still Blocker 2.
- That sensors were built by faction and settled by group: DM L33 says so itself.
- That a Starbase's light is each viewer's own for now: ADR-037 L23 records it, and station state on the server ends it.

**Restated, and carried in the restated form.** The tutorial runs two to five minutes, not "about five". Income is about 470 ore a minute, not 500. A neighbour's Miners leave a player about 64% of the belt, not half. The belt is off screen from the arrival points only. QUIC has run on Windows. "25 of 89 rows replaced" is 19 to 28 by definition.

**Dropped by the lead.**
- Lens F's count of "26 statements in 16 files" not run on Windows, and "14 answered" open bullets: the verifier could not reproduce either.
- Lens E's remedy that the higher-numbered ADR wins: ADR-029 to 031 were written before ADR-028.
- Lens D's reading that an art redraw was built on a superseded palette: by commit times it was parallel work.
- Lens F's migration in full (§5.5), and its claim that a task's reading set will outgrow an agent's context: that assumes whole files are read.
- My own first recommendation to freeze the build documents (finding 18).

**Raised by the verifiers and adopted.** Ore arrives with nobody playing (finding 2). A friend needs Windows 11, and the hand-over build has four unstated requirements (findings 3 and 17). The upgrade sheet in `Art/Cover Art/` (m14). `MVP-Flight.md` L7 (m15). Two parallel branches as the mechanism of drift, and the tests as the index of rules (§5.2). The verifiers also pointed out that the seven lenses put 51 questions to the owner on about 16 topics; §6 asks each once.

### 8.6 What was not verified

- **Nothing was built or run.** Every level 4 in §3 is the documents' word, tested only by the 40-statement sample.
- **Every *derived* figure** is arithmetic on documented constants: the five-minute tutorial, 500 ore a minute, 55,000 ore for the claim, the off-screen belt, the ruins inside the safe zone, the spacing between claims, bytes per player.
- **Whether the owner has played more than the documents record.** A run that left no note is invisible to this review. The same holds for the owner's conversations with the agents, which are not in the repository.
- **Anything on Windows**, and whether the bandwidth figures hold under MSVC.
- **The art beyond its file headers.** Tags, frames and slices were read; pixels were decoded for five files only.
- **CI results and pull-request discussion.** The GitHub connector did not connect in this session, so that CI is green is assumed from `AGENTS.md`, not seen.
- **Counts the verifiers did not re-run:** lens F's diff-cost ratios, its hex-colour and constant counts and seven of its ten findability tasks; lens E's table of 21 terms and its count of stale statements; lens G's census of 109 constants beyond a sample.
- **What the owner reads.** Finding 19 infers a load from the size of the record.
- **The clone is shallow.** Commit counts (163 since 2026-12-12 10:49 UTC) are lower bounds.
- **Estimates.** Slice counts, owner hours, reading speed (250 words a minute), bytes per token and the size of an agent's context are judgement or rules of thumb and are marked where used. Comparisons with how other games solve a problem, where a lens made them, were from the model's general knowledge and were not carried into this report as evidence.
- **The projection in §5.3** rests on two days of history.
- **One fact came from outside the repository.** The Windows floor for TLS 1.3 and QUIC over Schannel (finding 3) was checked against Microsoft's documentation on Microsoft Learn. Everything else is from the repository, as the owner asked.

### 8.7 Working files

The reviewing agents could not write files, so each returned its findings as text and the lead saved them. The four ledgers, seven findings files, two verification files and the lenses' read-only scripts (among them prototypes of the `links`, `adr-header`, `constants` and `palette` checks) are in the session's scratchpad at `/tmp/claude-0/s/624436539694/scratchpad/design-review/`. They are not in the repository and are lost when the session ends.
This report is one untracked file at the repository's root. It is not committed.
