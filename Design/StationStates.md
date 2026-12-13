# Station states

**Status: drafted 2026-12-13 from the owner's request, with the open questions answered the same day (§0). The art, the sprite format, its check and the client's drawing were built the same day (§9); the server's state and the wire were not (§5).** This file designs how every building looks when it is switched off, working, damaged in five stages and destroyed: the art, the sprite format, how `Tools/ArtGen` makes it, and what the game needs in order to show it. It replaces the damage half of `Design.md`'s *Station states* (two shared overlays and a generic wreck deck). The scaffold for a station under construction is unchanged. The format and its check are recorded in [ADR-034](ADR/ADR-034-station-state-sprites.md).

The markers are those of [`Story.md`](Story.md): **settled** parts carry the owner's date. **Proposed** parts are Claude's design, and the owner can change any of them.

A **building** here is every sprite in `Art/Orbitals` and `Art/Structures` except the `Structure-Wreck-*` and `Structure-Scaffold-*` decks: 28 today, 13 of them in the field around the Starbase (`STATION_PLACEMENTS`).

---

## 0. Owner's decisions — *settled 2026-12-13*

1. **Every building gets eight states:** **Dark** (switched off), **On** (working, as drawn today), **Damaged 1 to 5**, and **Destroyed**.
2. The reason is the tutorial ([`Story.md`](Story.md) §3): the claim's ruins start dark, and the Starbase starts dark and lights up.
3. **All 18 hand-drawn buildings become 3D models**, as the PowerStation and the Starbase did, so every state is generated (§4). The owner's drawings live on in git history.
4. **Dark and damaged together is not drawn yet.** The five `Damaged<n>_Dark` tags wait until station damage itself is built (§8).
5. **The story's two wrecks**, the Spacestation and the Depot, are **their own Destroyed state**, cold, not the generic `Structure-Wreck-2x2`.
6. **A destroyed floating station leaves a hulk**, like every other building. This changes `Design.md`, where a floating station left nothing.
7. **The thresholds of §2 stand**: integrity in fifths, and a fresh wreck smoulders for 60 seconds (`WRECK_SMOULDER_SECONDS`).
8. **1 × 1 buildings get a smaller damage overlay**, a small version of `Effect-StationDamage`, made when they get their states.
9. **Stations are damaged by players and by aliens**: other commanders outside the safe zone, and the alien faction once it appears. **Not by the drones.** How much damage, and from which weapons, is designed when station damage is built (§5).
10. **Repair is decided later**, with chapter 4 of the story, which waits on what ore is spent on.

---

## 1. The states — *proposed*

Two things vary, and they are kept apart:

- **power**: on or dark, meaning the lights, the glows and the animation;
- **integrity**: intact, damaged in five stages, or destroyed, meaning the structure itself.

The eight states are the combinations the game needs today: **On** and **Dark** are the intact building with power on and off; the five **Damaged** stages are drawn with power on, failing as the damage grows; **Destroyed** has no power. A dark building that is also damaged is not drawn yet (§8, 2).

**Each stage has one new cue that reads at the standard zoom** (640 × 360), so the player can tell the stages apart at a glance, not only from close up. **As built, every state but On is still**: a damaged building shows its first frame and does not turn, from stage 1 (the first draft stopped the animation only at stage 4). Stages 3 to 5 flicker between two frames.

| State | The structure | The lights | Effects (shared overlays, §3) |
|---|---|---|---|
| **On** | As drawn today. | All lit, animated as today: the Starbase's dish turns, the PowerStation's dome pulses. | None |
| **Dark** | As drawn today. | All off: windows unlit, beacons dark, glows cold (domes, hangar doors, the dig site), screens black. **No animation**: a dead station doesn't turn its dish. One exception: the dark Starbase keeps one beacon blinking slowly, because its Steward is awake (`Story.md` §3). | None |
| **Damaged 1** | Scorch marks round one point of impact. The silhouette is whole. | All lit. | None. The new cue is the scorch. |
| **Damaged 2** | More scorch. One breach: a hole in the plating with dark interior behind it. | One window strip out. | **Light** at breach 1: sparks and a thin smoke trail. |
| **Damaged 3** | A second breach. Plating stripped from one module down to its girders. A mast or a dish bent. | Half the lights out; the rest flicker (two frames). | **Light** at breaches 1 and 2. |
| **Damaged 4** | **The silhouette changes**: one module or arm partly torn away, its edges jagged. | Most lights out. The dish is gone. | **Heavy** at breach 1 (fire and a thick smoke column), **Light** at 2 and 3. |
| **Damaged 5** | A corner down to bare frame. Antennas and panels gone. Only the core stands whole. | Off, except red emergency lights. | **Heavy** at breaches 1 to 3, **Light** at 4 and 5. |
| **Destroyed** | A burnt-out hulk of **this** building: about a third of its structure, all scorched, still recognisable by its silhouette (the Starbase's ring broken in two places, the PowerStation's dome caved in). A decked building keeps its deck, torn at the front corner as the wreck decks are today. | None. | **Embers and smoke** at breaches 1 to 3 while the wreck is fresh (`WRECK_SMOULDER_SECONDS`, proposed 60), then **none**: a cold wreck. |

**What changes against `Design.md` today:**

- **Damage in five stages, not two.** The two shared overlays, **Light** and **Heavy**, stay, and the five stages are built from where and how many of them are placed, together with the building's own art.
- **A wreck of its own for every building.** The generic `Structure-Wreck-<a>x<b>` decks become the fallback for a building whose states aren't drawn yet.
- **Floating stations leave a hulk** (§0, 6). `Design.md` said a floating station leaves no wreck. The Starbase and the PowerStation now float, and a claim whose Starbase vanished without trace would read wrongly.
- **Cold wrecks need no art of their own.** `Story.md` §3 asks for wrecks without embers or smoke. Under this design a wreck is cold art with the heat in an overlay that times out, so a ruin thirty-one years old is simply a wreck whose smoulder ended long ago. The story's two wrecks (the Spacestation and the Depot) are then **their own Destroyed state** rather than a generic deck, which keeps them recognisable (§0, 5).

---

## 2. Thresholds and changes of state — *thresholds settled 2026-12-13 (§0, 7); the rest proposed*

A station has an **integrity** from 0 to 100 percent, held by the server like a ship's hull. Its stage follows in fifths:

| Integrity | Stage |
|---|---|
| 100 | Intact (On or Dark) |
| 80–99 | Damaged 1 |
| 60–79 | Damaged 2 |
| 40–59 | Damaged 3 |
| 20–39 | Damaged 4 |
| 1–19 | Damaged 5 |
| 0 | Destroyed |

- **Entering a worse stage** plays `Effect-Explosion-Small` at the newest breach, so the change is seen when it happens, not only noticed afterwards.
- **Destruction** plays `Effect-Explosion-Large` and `Effect-Debris` (as `Design.md` settles), then shows Destroyed.
- **Repair** walks the stages back up, with no effect.
- **Power on** plays a **`PowerUp`** sequence once, then On. The story needs it for the Starbase: the beacons first, then the windows deck by deck, then the hangar glow, over about two seconds (`Story.md` §3). For other buildings it is optional, and without one the change is a cut.
- **Power off** is a cut. A `PowerDown` sequence can be added the same way later.

---

## 3. The sprite format — *proposed*

**One file per building**, as now. The states are **tags** (`Story.md` §3 asks for "a layer or a tag, not a second file per station"):

| Tag | Frames | Plays |
|---|---|---|
| `On` | As many as the building's animation has today | Loops |
| `Dark` | 1 of 1 s (the Starbase: 2, for its slow beacon) | Loops |
| `Damaged1`, `Damaged2` | 1 of 1 s | Loops |
| `Damaged3` … `Damaged5` | 2: 0.7 s, then a 0.09 s flicker | Loops |
| `Destroyed` | 1 of 1 s | Loops |
| `PowerUp` | Optional, any length (the Starbase: 12 of 0.16 s) | Once, then `On` |

**Rules:**

- **All or nothing.** A building sprite either has **no state tags**, meaning it is On only and states fall back as below, or it has **all eight** state tags. `Tools/BakeSprites.py --check` enforces this, as it enforces the footprint, so a half-converted building fails CI rather than drawing nothing in a stage. As built, the check looks at a sprite in `Orbitals/` or `Structures/` once it carries any one of the eight names, and then wants all eight, no other tag, none twice, and `Breach_1` to `Breach_5` as 1 × 1 slices. A tag that is not a state's name does not make it a building with states. Since all 28 buildings got their states the same day, none is left without them.
- **The footprint does not change.** The `Footprint_<a>x<b>` slice is the same in every state, so blocking, draw order and drone routes never depend on damage.
- **Breach points.** A building with states carries five 1 × 1 slices, `Breach_1` to `Breach_5`, where the overlays sit. The overlay's own anchor is its `Breach` slice, (24, 56) in `Effect-StationDamage` and (12, 34) in `Effect-StationDamage-Small`, the half-size version a 1 × 1 building gets (§0, 8). Their order is the order damage spreads in, and the art of each stage puts its holes at the same points. A 1 × 1 building may put several breaches at one point.
- **Fire, smoke and sparks are never in the building's own frames.** They come only from the shared overlays. That keeps the damaged states static and cheap, and makes fire look the same on every building.
- **The fallback** for a building without states: On and Dark both show its one animation; the Damaged stages show it with the overlays at its footprint's centre; Destroyed shows the generic wreck deck of its size. The game can therefore use states before every building has its art.

**What it costs**, estimated and not measured:
- Seven extra static frames on all 28 buildings come to about **2.3 MB** of texture, trimmed as the bake trims (an upper bound of 4.6 MB untrimmed), on top of the 3.9 MB the buildings use today. Ships use about 50 MB.
- The estimate is one composited frame of each building, trimmed by the bake's own `_trim` and multiplied by seven. Identical frames share a cell in the bake.

---

## 4. How the art is made — *proposed*

All states are **generated** by `Tools/ArtGen`, from fixed seeds, so `Generate.py --verify` keeps reproducing them byte for byte. The owner retouches as wanted, as with all generated art. There are three kinds of building, and each needs its own route.

### The 3D models (8)

These are the Starbase, the PowerStation, the PowerPlant, the Fusionreactor, the Radar, the Greenhouse, the Habitat and the Module. A model's `parts(frame)` becomes `parts(frame, state)`, and the renderer gains three things. (This is the first draft's plan. What was built differs in its details, and §9 and `Tools/ArtGen/README.md` describe it.)

- **A lights-off material map.** In Dark, and for the lights a stage has lost: amber, glint and redlamp become an unlit glass and a dark grey, glass and energy domes go to their cold end, and screens go black. A model marks which of its parts are lights, so a stage can switch off "half the lights" deterministically.
- **Scorch.** A seeded noise darkens the hull ramp round each breach, wider at each stage.
- **Cuts.** A new shape, `cut`, is subtracted from the others: a ray passes through what it removes and finds the dark interior and the girders behind. Holes, torn modules and the bare frame of stage 5 are cuts at the breach points. Parts a stage loses (antennas, panels, the dish) are dropped from the list, and bent masts are rods at a new angle.

Destroyed is the same model with deep cuts, no lights and full scorch. Rendering every state takes about seven extra frames per building, a minute or two each at today's render speed.

### The 2D-generated buildings (2)

The MiningRig and the Solarfield are drawn by `MiningRig.lua` and `Solarfield.lua`. Each script takes a state parameter and draws the same changes in 2D. (As built, both became models instead, so they are damaged like the rest. The MiningRig's asteroid is still painted in 2D by `Rock.lua`, as the model's backdrop: §9.)

### The owner's hand-drawn buildings (18)

The other 18 have no model to cut. **The owner chose route (a)** (§0, 3): all 18 become models, built as the PowerStation and the Starbase were, from the owner's drawing as the reference. Route (b) is kept below for the record.

- **(a) Convert them to models,** as the PowerStation and the Starbase were.
  - Every state then comes for free, and damage looks the same on every building.
  - It replaces the owner's drawing, as the two conversions did, though the drawing lives on in git history. It is also the larger job: about the effort of the PowerStation for each building.
- **(b) A 2D state pass,** `States.lua`, over the composited sprite.
  - **Dark:** hide the `Lights` and `Beacons` layers, and recolour the light colours to unlit ones.
  - **Damage:** scorch noise, holes as dark polygons with girder lines at the breach points, and, from stage 4, chunks of the silhouette cut away along jagged edges.
  - **Destroyed:** the heaviest pass, on the torn deck.
  - The owner's drawing stays the base of every state. Damage drawn in 2D can't show what lies behind a hole, so it looks flatter than on a model.

**The field's hand-drawn buildings come first**, because the story shows them dark: the PlasmaAccelerator, the Biosphere, the City, the Depot, the Defenseplatform1, the Spacestation, the Satellite and the Tradeport. The other ten follow: the Aerostat, the Colony, the Construction, the Refinery, the Shipyard, the Shipyard1, the Shipyard3, the Unknown, the FOB and the Mine. The MiningRig and the Solarfield were to stay 2D scripts, and became models too (§9).

---

## 5. What the game needs — *proposed, built later*

None of this is needed for the art, and each piece is an engineering decision with its ADR when it is built.

- **State.** A station gets `power` (on or dark) and `integrityPercent` on the server, persisted per claim in the universe store ([ADR-022](ADR/ADR-022-universe-store.md)). The Starbase's lit state is already planned there (`Story.md` §3).
- **The wire.** One byte per station in the sector snapshot: the stage (0 intact, 1 to 5, 6 destroyed) and a power bit. That raises the protocol version.
- **Drawing.** `FlightScene` plays the state's tag instead of the whole sheet, places the overlays at the `Breach_<n>` slices, and plays the change-of-state effects of §2. Picking already reads the frame being drawn, so the Starbase stays clickable in every state. *Built 2026-12-13* (§9), from a state the client holds itself until the wire carries one.
- **What damages a station:** players and aliens, not drones (§0, 9). Today the laser stops on a station and does no damage ([ADR-007](ADR/ADR-007-server-laser.md)). Until station damage is built, the game shows only On, Dark, `PowerUp` and, for the story's ruins, Destroyed.

---

## 6. Build order — *proposed*

1. **The format:** state tags and breach slices, the all-or-nothing check in `BakeSprites.py --check`, and the fallback. *Built.*
2. **The Starbase:** all eight states and `PowerUp`. The story needs its Dark state and its light-up first. *Built.*
3. **The PowerStation**, then the other six models. *Built.*
4. **The field's eight hand-drawn buildings**, as models (§0, 3). *Built.*
5. **The other ten hand-drawn buildings**, as models, and the MiningRig and the Solarfield. *Built, the last two as models too.*
6. **The game** reads the states (`Story.md` §7, step 2), starting with the ruins drawn Dark and the Starbase's light-up. *The drawing is built; the server's state and the wire are not (§5).*

---

## 7. What it forecloses

- **A new building is not finished until it has all eight states.** That is 8 drawings instead of 1, and is cheap only for buildings that are models or generated, which pushes new buildings towards models.
- **Fire and smoke never belong to one building.** A building whose damage should look special (a reactor leaking plasma, say) needs an overlay of its own, not frames of its own.
- **A building's footprint is fixed across states.** A Destroyed hulk that should block less, or more, than the building did needs a change to this rule.

---

## 8. Open

The questions of the first draft were answered on 2026-12-13 (§0, 3–10). What is left:

1. **Dark and damaged together** (§0, 4): the five `Damaged<n>_Dark` tags, when station damage is built.
2. **Station damage itself**: how much each weapon does to a station, and whether stations shoot back (§0, 9).
3. **Repair** (§0, 10): whether stages can be repaired, and whether the story's ruins can be restored, with chapter 4.

---

## 9. What was built — *2026-12-13*

**The art.** All 28 buildings are 3D models in `Tools/ArtGen/Models/` and render all eight states, generated by the `stations` and `starbase` recipes of `Generate.py`. The 18 hand-drawn buildings were redrawn as models after the owner's drawings, keeping each one's deck or lack of one, its footprint and the idea of its animation. The MiningRig and the Solarfield became models too, so damage looks the same on every building. Only the Starbase has a `PowerUp` (12 frames, the red lamps first, then the lights by height, the hangar door and the hot bars last). How a model takes part, and the settings it can use, are in [`Tools/ArtGen/README.md`](../Tools/ArtGen/README.md) under *Station states*.

How the renderer draws each state:

- **Dark** turns every light to its unlit colour: amber and white to dark grey, red lamps to a dead red, hot to rust, glass and domes to cold glass. Lit windows go dark. Paint, such as the PowerStation's amber bands, stays.
- **Damage** is worked out round the five breaches, bigger at each stage: mottled **scorch** from stage 1, **holes** showing the girders behind from stage 2, and from stage 4 **chunks torn away**, with girders only on the torn module's outer shell, so its silhouette changes. Lights go out by a seeded hash (none, 12 %, 45 %, 80 %, then all but the red lamps), and stages 3 to 5 flicker over two frames. From stage 3 fragile parts (thin masts, small lamps) break off, and from stage 4 dishes go.
- **Destroyed** carves the deepest wounds at all five breaches, puts out every light and scorches the rest, which leaves a hulk still recognisable by its silhouette.
- A decked building's deck changes too (`Deck.lua`): its running lights go out in `Dark`, `Damaged4`, `Damaged5` and the first half of `PowerUp`, and in `Destroyed` its front corner is torn away to girder stubs and its plating scorched.

**The game** (client only). `GameCommon/StationState.h` holds the stage and the power bit, the stage for an integrity in fifths, the tag for a state, which overlays each breach gets, and the 60-second smoulder, with tests. `FlightScene` plays each station's state tag and puts `Effect-StationDamage` (or its small version on a 1 × 1 building) at the breaches, Light or Heavy per §1. A worse stage plays `Effect-Explosion-Small` at the newest breach, destruction plays `Effect-Explosion-Large`, and power on plays `PowerUp` once where the sprite has one. A building with no state tags falls back to its whole sheet. Every station starts in its placement's start state: the claim's ruins dark, the Spacestation and the Depot cold wrecks, and the Starbase dark until its player's story lights it ([ADR-037](ADR/ADR-037-tutorial-scene.md); `Story.md` §3).

**To look at the states**, a Debug build steps every station through them with **F10**: On, Dark, On (with the Starbase's light-up), Damaged 1 to 5, Destroyed, and round again.

**Not built:** the server's integrity and power, the snapshot byte and the protocol version (§5), the debris when a station is destroyed, `Damaged<n>_Dark` (§8, 1), and anything that damages a station (§8, 2).
