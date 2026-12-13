# The story — Reclamation

**Status: drafted 2026-12-13 from the owner's answers (§0). Nothing here is built.** Chapters 1–3 are written in full and teach only what the game has today: flight, the laser, the safe zone, and ordering Miners for ore. Chapters 4–6 are outlines that wait on decisions still open in [`Design.md`](Design.md) §2, and they settle none of them.

The story has two jobs. It is the **tutorial**: it walks a beginner through each control once, in an order that makes sense. And it is the **hook**: it gives the first session a reason, a voice and an ending, so a beginner wants a second one. It also explains the scene. Today the field around the Starbase is a test bed from MVP 1 ([`MVP-Flight.md`](MVP-Flight.md) §5), chosen so every footprint size appears. It holds a city, a tradeport, a power station and a research dome, all working and all built by nobody, in a game whose core is building your own outpost. The story turns that field into the ruins of one outpost of a dead colony, and makes it the first player's claim.

The markers are those of [`MVP-Flight.md`](MVP-Flight.md): **settled** parts carry the owner's date. **Proposed** parts are Claude's design, and the owner can change any of them. That includes every name and every line of dialogue, which are first drafts.

---

## 0. Owner's decisions — *settled 2026-12-13*

1. **The premise is Reclamation**: the player is one of many commanders sent back to a dead colony, each holding a claim on one Starbase.
2. **The tutorial runs in the player's own claim, in the shared sector.** There is no private instance. The player's Starbase and its safe zone are the classroom, and open PvP starts at the zone's edge as everywhere else.
3. **It is told by a station AI and the objectives panel.** The AI speaks in short text lines in a comms panel, and the HUD's objectives panel shows the current goal. There are no portraits or cutscenes.
4. **The tone is quiet, with dry humour.** The place is dead and the story treats that seriously. The AI's understatement keeps it from being bleak.
5. **The payoff of chapter 3 is the Starbase lighting up.** The Starbase starts dark and comes alive on the first delivery of ore. That needs a dark state of `Orbital-Starbase`.
6. **The tutorial can be skipped, and the end is the same.** On first arrival the AI offers to skip. Skipping leaves the player where chapter 3 ends: the Starbase lit and the Miners free to order.
7. **The old field becomes dark ruins.** The stations stay where they are but are drawn dead, with their lights off. Some are replaced by wreck decks. They are the old colony. **Amended the same day:** the ruins belong to the claim around them, one cluster per claim, not shared by the sector (decision 10).
8. **The drones are the colony's own defence drones, hijacked.** That is why they have human hulls. The aliens themselves (`Art/Aliens`) appear later, in chapter 6.
9. **The AI is the Starbase's own**: the colony-era intelligence of the claimed Starbase, asleep for a generation. Every player's Starbase has its own.
10. **Each player's claim is a site of its own, away from other claims.** Players do not start around the same station. A claim is the player's Starbase, its own ruins, and a belt and a sentry route near it. Players meet in the open space between claims, or by flying to one another's.
11. **Every claim has its own belt.** It is part of the claim template, so every beginner can mine without competing. This replaces `Design.md`'s one or two belts a sector.
12. **Claims start just beyond sensor range of each other**: a neighbour is not seen from home but is a short flight away. The spacing is tuned by feel.
13. **There is no shared landmark.** A sector is claims and the open space between them. Players meet by chance or by flying to each other.
14. **New commanders are protected from other players until chapter 3 ends**, or until they skip it. Until then other players can't damage them and they can't damage other players; the drones still can. The protection ends on the first delivery of ore.
15. **The dark states are tags in each building's own sprite**, not files of their own: `Dark` and `Destroyed` on every building, and `Dark` and `PowerUp` on the Starbase ([ADR-034](ADR/ADR-034-station-state-sprites.md), [`StationStates.md`](StationStates.md)). Replaces "files of their own", the same day.
16. **Flying off before answering the skip offer is going on.** Setting a speed on first arrival takes the offer away; nobody is held in front of a question.
17. **The first arrival is (54, 25)**, eleven tiles east of the deck: the dark Starbase is on screen at zoom 1.0 (its centre 224 px left of and 112 px above the ship in the 640 × 360 view) and 1.2 is a real flight.
18. **The Steward has no number.** Every claim's AI is *the Steward*.

---

## 1. Premise — *proposed*

**The colony.** A generation ago this sector held **Halden Colony**, spread across it as dozens of **outposts**. Each was a starbase with its own cluster of stations around it (power, a research dome, habitats, a tradeport) and a mining rig at the nearest rocks. It mined and traded and was unremarkable. Thirty-one years ago, in one night the survivors called **the Silence**, every station went dark at once, the crews were gone, and the defence drones turned on anything that moved. Nobody who saw it came back to say what did it.

**The Charter.** The **Colonial Reclamation Office** has now decided the sector is worth having back. It does not have the ships to retake it, so it issues **Reclamation Charters** instead. Each commander gets a frigate, a charter and a claim on **one outpost** whose starbase is still sealed: the starbase, the ruins around it and whatever they make of them are theirs. This is why the sector fills with players, and why each of them starts somewhere different. Every one of them holds the same kind of charter, the game's persistence is the charter's promise, and nobody is the chosen one. The Office stays far away and is heard of rather than heard from, so the game never needs a human character on screen.

**The Steward.** Each claimed Starbase holds its own **Steward**, the administrative intelligence that ran it before the Silence. It shut itself down to keep the hull sealed and woke only to refuse docking to drones. It is competent, polite and thirty-one years out of date. It is glad of company and too proud to say so. It is the player's only voice in the tutorial and stays with them afterwards, so its voice is the one decision in this file that is hardest to change later.

**The sentries.** The drones are Halden's own defence drones. On the night of the Silence they stopped answering the Steward and started answering *something else*, and they still fly their old patrol routes. They wear the colony's hull (the `Spaceship-Destroyer` stand-in) in Red, the colour they now carry. Destroyed drones return after `DRONE_RESPAWN_TICKS` ([`MVP-Combat.md`](MVP-Combat.md) §4). The story says so outright: something out there still runs the drone bay. That is the thread chapter 6 pulls.

**The aliens.** They are never seen in chapters 1–5. Their absence, and the drones' new master, is the mystery. When they appear they are the enemy faction `Design.md` settles, not a twist that recasts the colony.

**Names.** *Halden*, *the Silence*, *the Colonial Reclamation Office*, *Reclamation Charter* and *Steward* are proposals. The sector keeps the HUD's placeholder label, **Sector A-17**, until sectors have names (`Design.md` §2).

---

## 2. How it is told — *proposed*

**Two HUD panels**, both on the left as in the sample screen, both display-only except the skip choice:

- **Objectives**, under the top bar: the current chapter's name and **one goal at a time**, in the imperative ("Fly to the Starbase"). Once a goal is met it turns green and fades over two seconds, and the next one appears; the fonts have no tick mark. A hint line under the goal names the keys, and appears only after a delay without progress (`HINT_DELAY_TICKS`, 8 seconds).
- **Comms**, below the objectives: the Steward's lines, newest at the bottom, each on screen for long enough to read (3 seconds and 0.4 a word, `COMMS_TICKS_PER_WORD`) and then fading. Lines that come together appear two seconds apart. The panel holds the last four, and a line too long for the panel wraps. Nothing pauses the game and no line needs a click, because it is a shared universe and the drones don't wait.

The timings and the rules behind them are in [ADR-036](ADR/ADR-036-story-panels.md).

Both panels use DirectWrite text over the pixel-art panels ([ADR-021](ADR/ADR-021-hud-and-directwrite-text.md)), in `Art/UI/UI-Hud` slices like the rest of the HUD ([`HUD.md`](HUD.md)).

**The Steward's voice:**

- **Short.** One sentence per line, at most about 90 characters, and at most three lines in a row before the player does something. Nobody reads a paragraph while flying.
- **It names the key once.** The hint line carries the controls, and the Steward talks about the place. "W opens the throttle" is a hint. "The docking clamps froze in the second winter" is the Steward.
- **The humour is understatement, never a joke at the player's expense.** It doesn't wink at the fourth wall, and it doesn't use the words *tutorial*, *game*, *player* or *click*.
- **It is never wrong and never in a hurry.** When the player fails, it reports the fact and moves on.
- **It speaks for the place.** Each line should tell the player something about Halden, or about the Steward, as well as what to do.

---

## 3. The scene — *proposed*

**The claim is a template.** Today's field is the first claim, and its layout is the template every claim is stamped from (§0, 10): the Starbase, the ruins, the belt and the sentry routes. Coordinates in this file are today's field's; in the template they are relative to the claim's corner. The stamped claims are identical to begin with. Varying them (a different set of ruins, a different belt) is a later choice, not needed for the tutorial.

**The ruins.** The thirteen stations of `STATION_PLACEMENTS` other than the Starbase keep their places and footprints, so blocking, draw order and drone routes are unchanged. They are this claim's ruins, not the sector's: another player can fly in and see them, but they are no landmark everyone starts at. Each is drawn in a **dark state**: window strips, running lights and beacons off, glow layers (the PowerStation's dome, the Fusionreactor's dome, the MiningRig's dig site) cold, and no animation, since a dead station doesn't turn its dish. Two of them are wrecks, to break the pattern and to give chapter 5 a place to salvage. **Each is its own building's Destroyed state, cold** (the owner, 2026-12-13, [`StationStates.md`](StationStates.md) §0, 5), so it stays recognisable as what it was:

| Now | In the ruin | Why |
|---|---|---|
| `Orbital-Spacestation` (12, 22), 2×2 | Its Destroyed state | The colony's traffic control, the first thing the drones turned on |
| `Orbital-Depot` (22, 34), 2×2 | Its Destroyed state | A second wreck, on the far side of the field |
| The other eleven | Dark state of their own sprite | The landmarks stay recognisable, and the PowerStation is visible from the claim |

A fresh wreck smoulders, which fits a wreck from today's fight but not one thirty-one years cold. Under [`StationStates.md`](StationStates.md) the Destroyed art is cold and the embers and smoke are an overlay that ends after `WRECK_SMOULDER_SECONDS`, so the ruins are simply wrecks whose smoulder ended long ago.

**The claim.** The player's Starbase is the one station that isn't a ruin. It is **dark** until the first ore is delivered: hangar doors closed and unlit, windows dark, one beacon mast blinking slowly (the Steward is awake, barely). On the first delivery it **lights up** over about two seconds: the beacons first, then the window strips deck by deck, then the hangar glow. After that it is the lit Starbase of today. The lit state is per player and persists ([`MVP-Mining.md`](MVP-Mining.md) §0, 10).

**Where the player arrives.** On their **first arrival only**, the Frigate jumps in at **`STORY_ARRIVAL_WORLD`** ((54, 25), eleven tiles east of the deck and just inside the safe zone, §0, 17), facing the Starbase, with the shared jump-in effect. It puts the dark Starbase on screen with room to fly to it. Every later arrival and respawn uses `SHIP_START_WORLD`, as now.

### The art — *drawn by the owner (settled 2026-12-13); the file conventions proposed*

1. `Orbital-Starbase`: a **dark state** and a **light-up** sequence.
2. A **dark state** for each of the eleven ruins that stay. A layer or a tag, not a second file per station; the bake convention is the ADR's to decide.
3. The **Destroyed** states of the Spacestation and the Depot ([`StationStates.md`](StationStates.md)), shown cold.

*All three were drawn on 2026-12-13* ([ADR-034](ADR/ADR-034-station-state-sprites.md)): every building has `Dark` and `Destroyed` tags, and the Starbase has a `PowerUp` and a two-frame `Dark` with its beacon blinking. The game shows them from the start: the ruins and the two wrecks from the placement table, and the Starbase dark until the server says it is lit ([ADR-037](ADR/ADR-037-tutorial-scene.md)).

---

## 4. Chapters 1–3 — *proposed*

Each step has a **goal** for the objectives panel, a **trigger** the server checks, the **Steward's lines** in order, and what it **teaches**. The lines are first drafts.

### Chapter 1 — Arrival

*Teaches: throttle, turning, braking.*

**1.1 Contact.** The Frigate jumps in at `STORY_ARRIVAL_WORLD`, and the Starbase ahead is dark. No goal yet.

> Contact. Navy hull, colonial transponder. Hello.
> I am the Steward of this starbase. I was told to expect a commander.
> That was thirty-one years ago. I kept the lights off to save power.

The **skip offer** follows, the only clickable thing in the comms panel (§5):

> If you've done this before, I can skip the introductions. **[Skip]  [Go on]**

Setting a speed before answering counts as *Go on* (ADR-035), so a player who flies off at once is never held in front of the question.

**1.2 Fly to the Starbase.** Trigger: the Frigate within 3 tiles of the Starbase's deck.
Hint: *W raises your speed and S lowers it. A and D turn.*

> I'd come out to meet you, but I am a starbase.

**1.3 Come to a stop alongside.** Trigger: the Frigate's set speed is zero within 4 tiles of the deck.
Hint: *Hold S to slow to a stop. There is no reverse.*

> The docking clamps froze in the second winter. Stay alongside, I'll keep an eye on you.

### Chapter 2 — Sentries

*Teaches: the safe zone and its edge on the minimap, the laser, shields and hull, retreating.*

**2.1 Fly out past the ring.** Trigger: the Frigate outside the safe zone.

> You should know about the drones. The colony built them to protect us.
> They stopped answering to me on the night everyone left. They answer to something else now.
> The ring on your map is as far as my protection reaches. Nothing fires inside it, not them and not you.

**2.2 Destroy a sentry.** Trigger: a drone is destroyed, and the player's laser struck it in its last `STORY_KILL_CREDIT_TICKS` (300, five seconds; a strike on the shield counts). Another commander finishing it off still counts. A ram does not count: the goal teaches the laser.
Hint, once a drone is sensed: *Space fires the laser along your heading.*

> Red hull, closing. That one is ours. Was.

The first time the Frigate's **shield reaches zero**:

> Shields down. The ring is behind you, and they won't follow you in.

If the **Frigate is destroyed**, it returns after `RESPAWN_TICKS` as now and the goal stays:

> Welcome back. I've left that out of the log.

When the trigger fires:

> One fewer. They'll be back. Something out there still runs the drone bay.

### Chapter 3 — Ore

*Teaches: selecting with the mouse, ordering, the stockpile, protecting ships you don't fly.*

**3.1 Select a Miner.** Trigger: either Miner selected. Hint: *Left-click a Miner, or its row in the Miners panel.* A selection is the client's alone, so the server has no step for it: the client shows 3.1 inside 3.2 until a Miner is selected (ADR-035).

> The hangar still has two mining ships. They've been waiting for an order for thirty-one years.
> They're very patient. I'd like them to be less patient.

**3.2 Send it to a rock.** Trigger: a Miner has a `MineOrder`. Hint: *With a Miner selected, right-click an asteroid.*

> The belt is north-east of us, past the ring. Any rock will do. They aren't fussy.

**3.3 Send the other one.** Trigger: both Miners have a `MineOrder`. Hint: *Shift + left-click adds a ship to the selection.*

> And the other. They work better as a pair. So did most of us.

**3.4 Deliver ore to the Starbase.** Trigger: the player's first delivery ([`MVP-Mining.md`](MVP-Mining.md) §1).

> The belt is outside the ring. If the drones find them, they won't argue. You might.

If **a Miner is destroyed**, the goal stays. The Miner returns docked after `MINER_RESPAWN_TICKS` and keeps its order:

> We've lost a Miner. The hangar will build another. It's slow, but it means well.

On the trigger, the **Starbase lights up** (§3), and the stockpile appears in the top bar as it does today:

> Ore received. Patching the main bus.
> There. Lights on. I'd forgotten what the hangar looked like.
> This is your starbase now, Commander. Let's see what else we can wake up.

**After chapter 3** the objectives panel holds one standing goal, *Keep the ore coming*, with no trigger, until chapter 4 exists. The comms panel falls silent except for the Miner-lost line, which stays.

---

## 5. Rules of the tutorial — *proposed*

**The server decides progress; the client tells it.** Every trigger is a server fact: a position, a destruction, an order, a delivery. The player's **story step** is part of their persisted state, beside the stockpile, in the universe store ([ADR-022](ADR/ADR-022-universe-store.md)). The client keeps the text, keyed by step, and shows the panels. A crash loses at most what the checkpoint loses.

**Nothing is locked.** The Frigate can fire, the Miners can be ordered and the belt can be mined from the first second. Steps are still shown in order, but a step whose trigger has already been met is ticked as soon as it comes up, with its lines shortened to the last one. A player who mines before chapter 3 lights the Starbase early, and chapter 3 then completes on arrival. This keeps the tutorial from fighting a player who reads ahead, and means it never needs to disable a control.

**Skipping** (§0, 6) sets the story step to *after chapter 3* and lights the Starbase. It changes nothing else: no ore is granted and the Miners stay docked. The offer appears once, on first arrival. Declining it is final, because a skip in the middle of chapter 2 has no clean definition.

**Other players.** The tutorial runs in a shared sector (§0, 2), so beginners will meet other commanders. **Until chapter 3 ends, or is skipped, no other player can damage them and they can damage no other player** (§0, 14); the drones still can, because the drones are the lesson. The server enforces it like the safe zone, as one more case of who may damage whom, and it ends on the commander's first delivery of ore. Beyond that, the tutorial guarantees that **every goal can be finished inside the safe zone or within sight of it**: 2.2 against the drone route nearest the claim, 3.4 across the short haul `MVP-Mining.md` places.

**One claim today.** The game has one claim, the Starbase at (37, 22), and the one player holds it. Each new player will get a claim of their own, stamped from the template (§3) **just beyond sensor range of the nearest claim** (§0, 12), so a neighbour is not seen from home but is a short flight away. Too close and a beginner's sentry route is shared with a stranger's; too far and the sector feels empty. The spacing is tuned by feel. How a new claim's place is chosen is open.

**What it costs.** Every claim brings its own drones and its own belt, so the server's load grows with the number of claims, including claims whose owner is offline. The measurement run ([ADR-016](ADR/ADR-016-measurement-run.md)) measured one field's worth of drones and rocks, not hundreds. Whether an empty claim's drones and rocks are simulated while nobody is near is an engineering decision for when claims are built. Every claim has its own belt: the owner settled the conflict with `Design.md`'s *Asteroids* that way (2026-12-13), and it is why 400 players' Miners at one belt is no target (`MVP-Mining.md` §0, 20).

---

## 6. Chapters 4–6 — *open*

These are the arc's direction, not decisions. Each waits on something open in `Design.md` §2, and none is built before the owner settles it there.

| Chapter | The beat | Teaches | Waits on |
|---|---|---|---|
| 4. First light | The Steward finds a module in the hangar's stores that ore can rebuild. The player places it on their claim and watches it rise out of its scaffold. | Building | What ore is spent on and what building costs. Since the ruins belong to the claim (§0, 10), restoring one of them, rather than building new, becomes possible too. |
| 5. Salvage | The Steward wants the traffic-control logs from the wreck at (12, 22). The player flies a Probe or a Miner out to it, and the logs start research. | Research, ordering a ship that isn't a Miner | The research tree, and orders for other classes. |
| 6. The drone bay | The logs say where the drones' new orders came from. It is another sector. The player charges a jump, and on the other side is the first thing nobody has seen and come back from. | FTL, the aliens | Sectors, the FTL charge-up, and alien behaviour. |

---

## 7. What has to be built — *proposed*

In the order it can be built. Each piece that is an engineering decision gets its ADR in the commit that builds it (AGENTS.md §6).

1. **Art** (§3): the dark Starbase and its light-up, the ruins' dark states and the cold wrecks. It doesn't depend on any code.
2. **The scene**: the field as a claim template placed at an offset, so a second claim can be stamped beside the first; the ruins drawn dark, the two wreck swaps in the placement table, `STORY_ARRIVAL_WORLD` on first arrival, and the Starbase's lit state per player. *Built* ([ADR-037](ADR/ADR-037-tutorial-scene.md)) except the claim template, which the owner deferred (2026-12-13) until a second claim is needed; not yet run on the owner's machine.
3. **Story state on the server**: the step, the triggers in §4, skip, and persistence in the universe store. *Built* ([ADR-035](ADR/ADR-035-story-state-on-the-server.md)), with newcomer protection and the step on the wire; the Starbase's light goes with the step (ADR-037).
4. **The objectives and comms panels** in the HUD, with the skip choice as their one clickable control. *Built* ([ADR-036](ADR/ADR-036-story-panels.md)); not yet run on the owner's machine.
5. **The text**: the lines of §4, kept in one table. *Built* as `GameApp/StoryText.cpp`, a C++ table with nothing but the text in it, rather than a file read at run time: a line is edited there and the game rebuilt (ADR-036, decision 1).

---

## 8. Open

- **The names** of §1, and every line of §4, are drafts until the owner reads them.
- **Three pieces of text the panels needed that §4 does not have**, drafted by Claude in `StoryText.cpp`: 2.1's hint, *The ring on the minimap is the edge of the safe zone.*; the Steward's answer to *Skip*, *Understood. The hangar is yours, Commander.*; and what the objectives panel shows once the tutorial is over, the heading *Standing orders* and the goal *Keep the ore coming*. Whether the panel should show anything at all after chapter 3 is the owner's call.
- **Chapters 4–6** (§6).
- **How a new claim's place is chosen** (§5).
