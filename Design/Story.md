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
15. **The owner draws the dark states**, in files of their own (§3, "The art").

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

- **Objectives**, under the top bar: the current chapter's name and **one goal at a time**, in the imperative ("Fly to the Starbase"). Once a goal is met it is ticked and fades, and the next one appears. A hint line under the goal names the keys, and appears only after a delay without progress (`HINT_DELAY_SECONDS`, starting at 8).
- **Comms**, below the objectives: the Steward's lines, newest at the bottom, each on screen for long enough to read (`COMMS_SECONDS_PER_WORD`) and then fading. The panel holds the last four. Nothing pauses the game and no line needs a click, because it is a shared universe and the drones don't wait.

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

**The ruins.** The thirteen stations of `STATION_PLACEMENTS` other than the Starbase keep their places and footprints, so blocking, draw order and drone routes are unchanged. They are this claim's ruins, not the sector's: another player can fly in and see them, but they are no landmark everyone starts at. Each is drawn in a **dark state**: window strips, running lights and beacons off, glow layers (the PowerStation's dome, the Fusionreactor's dome, the MiningRig's dig site) cold, and no animation, since a dead station doesn't turn its dish. Two of them become wreck decks, to break the pattern and to give chapter 5 a place to salvage:

| Now | In the ruin | Why |
|---|---|---|
| `Orbital-Spacestation` (12, 22), 2×2 | `Structure-Wreck-2x2` | The colony's traffic control, the first thing the drones turned on |
| `Orbital-Depot` (22, 34), 2×2 | `Structure-Wreck-2x2` | A second wreck, on the far side of the field |
| The other eleven | Dark state of their own sprite | The landmarks stay recognisable, and the PowerStation is visible from the claim |

The wreck art has **embers and smoke**, which fits a wreck from today's fight but not one thirty-one years cold. The ruins need **cold wrecks**: the same decks without embers, smoke or glow.

**The claim.** The player's Starbase is the one station that isn't a ruin. It is **dark** until the first ore is delivered: hangar doors closed and unlit, windows dark, one beacon mast blinking slowly (the Steward is awake, barely). On the first delivery it **lights up** over about two seconds: the beacons first, then the window strips deck by deck, then the hangar glow. After that it is the lit Starbase of today. The lit state is per player and persists ([`MVP-Mining.md`](MVP-Mining.md) §0, 10).

**Where the player arrives.** On their **first arrival only**, the Frigate jumps in at **`STORY_ARRIVAL_WORLD`** (proposed: (54, 25), eleven tiles east of the deck and just inside the safe zone), facing the Starbase, with the shared jump-in effect. It is meant to put the dark Starbase on screen with room to fly to it; whether eleven tiles does is open (§8). Every later arrival and respawn uses `SHIP_START_WORLD`, as now.

### The art — *drawn by the owner (settled 2026-12-13); the file conventions proposed*

Thirteen new files: a dark Starbase with its light-up, eleven dark ruins and a cold wreck. They are drawn by hand in Aseprite.

**Each is a new file beside the lit one, never new frames in it.** Almost every station in the field is reproduced by a `Tools/ArtGen` recipe: the Starbase, the power buildings, the Fusionreactor, the mining rig and the solar field are generated, and the other orbitals are conversions regenerated from git history. Running `Generate.py` rewrites those files and would erase hand-drawn frames inside them. A separate file has no recipe, so nothing overwrites it, and `Generate.py --verify` keeps passing because the lit files are untouched. The name is the lit file's name plus **`-Dark`**, or **`-Cold`** for the wreck, in the same folder.

**Start every file by duplicating the lit one** (open it, *File → Save As* under the new name). Duplicating keeps three things that must not change:

- **The canvas size.**
- **The deck.**
- **The `Footprint_<a>x<b>` slice**, at the same rectangle. The bake refuses a station without one. The game also places the sprite by this slice and checks it against the station's footprint, so a slice that moves by one pixel draws the station one pixel off.

**The rules every `Art/` file already follows still apply** (`Design.md`, "Art in `Art/`"):

- The bottom layer is `BG`, filled `#090a14`.
- Normal blending only, and no opacity on a group.
- Only VGA's 256 colours; alpha is free.
- No frame shorter than 20 ms.
- **Don't use the four hull steps** `#454545` `#929292` `#b6b6b6` `#cacaca`: they are reserved for ship hulls, which the faction recolour swaps.
- A hidden layer is not baked. Hiding a `Lights` layer therefore turns its lights off, but deleting it is clearer.

**What "dark" means**, the same on every station:

- **Lights off.** Every light source is off: amber windows and running lights, the amber dots on the deck rims, red beacon lamps, cyan and white glow. A dark window is one step darker than the wall around it, not black, so the building keeps its shape.
- **Dead lamps.** An unlit beacon is a dull red-brown lamp, not gone.
- **Cold glow.** Glow becomes the muted grey-blue of cold glass.
- **Same shading.** The lighting from the top left stays as it is.
- **Breaches are optional.** A few cold holes showing a dark interior are fine. Fire, smoke and sparks are not: those are today's damage, not thirty-one years old.

**The files:**

| New file | Duplicated from | Frames and tags | What changes |
|---|---|---|---|
| `Art/Orbitals/Orbital-Starbase-Dark` | `Orbital-Starbase` | **`Dark`**: a loop of 2 frames, one beacon lamp on for about 200 ms and off for about 1,800 ms. **`LightUp`**: plays once, about 2 s, e.g. 12–16 frames of 120–160 ms. | `Dark`: windows dark, hangar doors closed and unlit, deck lights off, every beacon off but one mast's lamp. `LightUp`: the beacons first, then the window strips deck by deck, then the hangar glow. **Its last frame is pixel for pixel `Orbital-Starbase`**, so the change to the lit file shows no jump. |
| `Art/Structures/Structure-PowerStation-Dark` | `Structure-PowerStation` | 1 frame | The glass reactor dome is cold: no cyan, no lattice light, no white core. The amber vents and mast lamps are off, and the solar cells are dull. |
| `Art/Structures/Structure-Fusionreactor-Dark` | `Structure-Fusionreactor` (8 frames) | 1 frame | The dome is dark, with no pulse. The amber windows, the light panel and the green and teal blocks are off. |
| `Art/Structures/Structure-PowerPlant-Dark` | `Structure-PowerPlant` | 1 frame | The amber slots, the red-lit strip and the roof screen are off. |
| `Art/Orbitals/Orbital-PlasmaAccelerator-Dark` | `Orbital-PlasmaAccelerator` (18) | 1 frame | The ring is still, with its amber bands off. |
| `Art/Orbitals/Orbital-Solarfield-Dark` | `Orbital-Solarfield` (6) | 1 frame | No glint, and the cells are dull. |
| `Art/Orbitals/Orbital-Biosphere-Dark` | `Orbital-Biosphere` (18) | 1 frame | Lights off. The planting may go brown: thirty-one years without care. |
| `Art/Orbitals/Orbital-City-Dark` | `Orbital-City` (4) | 1 frame | Every window off. |
| `Art/Orbitals/Orbital-Defenseplatform1-Dark` | `Orbital-Defenseplatform1` (69) | 1 frame | The turret is still and its lights are off. |
| `Art/Orbitals/Orbital-Satellite-Dark` | `Orbital-Satellite` | 1 frame | The `Lights` layer is off. |
| `Art/Orbitals/Orbital-Tradeport-Dark` | `Orbital-Tradeport` | 1 frame | The `Lights` layer and the amber windows and stripes are off. |
| `Art/Orbitals/Orbital-MiningRig-Dark` | `Orbital-MiningRig` (4) | 1 frame | The molten dig site has cooled to dark rock, and the rig's lights are off. |
| `Art/Structures/Structure-Wreck-2x2-Cold` | `Structure-Wreck-2x2` (4) | 1 frame | No embers, smoke or glow, and the `Lights` layer is off. It replaces the Spacestation and the Depot (above). |

A one-frame file needs no tag, because the whole sheet is the one frame. **Delete the frames you don't need**, rather than leave them.

**The order:**

1. **The Starbase.** It is chapter 3's payoff, and the first thing the player sees.
2. **The PowerStation, the Fusionreactor and the City.** They are the largest ruins and the ones seen first.
3. **The rest**, in any order.
4. **The cold wreck.**

**Check before committing:** `python Tools/BakeSprites.py --check`. It is what CI's sprite job runs, and it names the file and the rule a sprite breaks.

**One file at a time is fine.** Until a `-Dark` or `-Cold` file exists, the game draws the lit sprite in its place, so each file shows up in the game as soon as it is committed.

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

**2.2 Destroy a sentry.** Trigger: a drone is destroyed, and the player's ship dealt damage to it in its last `STORY_KILL_CREDIT_TICKS` (proposed 300, five seconds). Another commander finishing it off still counts.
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

**3.1 Select a Miner.** Trigger: either Miner selected. Hint: *Left-click a Miner, or its row in the Miners panel.*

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

**What it costs.** Every claim brings its own drones and **its own belt** (§0, 11), so the server's load grows with the number of claims, including claims whose owner is offline. The measurement run ([ADR-016](ADR/ADR-016-measurement-run.md)) measured one field's worth of drones and rocks, not hundreds. Whether an empty claim's drones and rocks are simulated while nobody is near is an engineering decision for when claims are built.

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
2. **The scene**: the field as a claim template placed at an offset, so a second claim can be stamped beside the first; the ruins drawn dark, the two wreck swaps in the placement table, `STORY_ARRIVAL_WORLD` on first arrival, and the Starbase's lit state per player.
3. **Story state on the server**: the step, the triggers in §4, skip, and persistence in the universe store.
4. **The objectives and comms panels** in the HUD, with the skip choice as their one clickable control.
5. **The text**: the lines of §4, kept in one table the client reads, so the owner can edit them without touching code.

---

## 8. Open

- **The names** of §1, and every line of §4, are drafts until the owner reads them.
- **The Steward's unit number.** Each claim has its own Steward. Whether they are numbered (so the player's is "Steward 7", say) and whether the number means anything is open.
- **The first-arrival point** (§3): at eleven tiles the dark Starbase may start off screen at zoom 1.0. Moving it to about seven tiles, or starting a zoom step out, are the choices.
- **Chapters 4–6** (§6).
- **How a new claim's place is chosen** (§5).
