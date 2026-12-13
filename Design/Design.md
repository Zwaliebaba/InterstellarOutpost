# Interstellar Outpost — Design

What the game *is*. [`AGENTS.md`](../AGENTS.md) says how the code is written; this file says what is built. It records only what the owner has decided. Anything not written here is still open, and a task that depends on it asks the owner first.

Each decision carries the date it was taken. To change one, edit it here and give the new date. Don't let code drift away from it.

---

## 1. Settled

### Foundations

| Decision | Detail | Decided |
|---|---|---|
| Setting | A space game. | before 2026-12-12 |
| Projection | Isometric. | before 2026-12-12 |
| Art | Pixel art. | before 2026-12-12 |
| Play space | **Space only.** There are no planet-surface maps. | 2026-12-12 |
| Genre | An **MMO**. The server is authoritative. Until it is split out, the client executable runs the server in-process. Engineering: [ADR-004](ADR/ADR-004-client-server-libraries.md), [ADR-006](ADR/ADR-006-in-process-server.md). | 2026-12-12 |
| Server platform | **Windows only.** | 2026-12-12 |

### Play

| Decision | Detail | Decided |
|---|---|---|
| Player control | **Both, layered.** The player pilots their own ship directly and also commands other ships. | 2026-12-12 |
| Core of play | **Both, layered**: the player flies their own ship (as the MVP does) **and** builds an outpost, gathers resources, researches and commands fleets in real time from it, as the mockup's HUD shows (resources, objectives, fleets, build, research). | 2026-12-12 |
| Combat | **PvE and PvP, by zone.** Each player's starbase has a **safe zone** around it; **everywhere else in a sector is open PvP**. The server enforces the zones. Replaces "PvE by default, PvP only in marked zones". | 2026-12-12 |
| Session shape | **A persistent universe.** What a player owns survives logging off, and **everything persists**: ships, stations, cargo, resources and research progress, per player. | 2026-12-12 |
| Scale | **Hundreds of players** on one server at once. | 2026-12-12 |
| Universe shape | **Sectors**: the universe is divided into star systems, and **space has no edge**: a ship can fly as far as it likes in any direction, with no wall to stop it. The **battlefield** is the sector a player is in. Replaces "bounded star systems", the first answer. | 2026-12-12 |
| Travel between sectors | A sector is **a star system** with one planet backdrop. A ship changes sector by **FTL jump from anywhere**, after a charge-up, shown with the shared jump effects. | 2026-12-12 |
| Sensors | A player sees the whole sector's map, its stations included, but **only the ships within their own or their allies' sensor range**. The Electronic Warfare ship's radar sweep extends it. The server sends a player only what their sensors reach. | 2026-12-12 |

### Factions

| Decision | Detail | Decided |
|---|---|---|
| Faction count | **8** faction colours. | 2026-12-12 |
| Team colour | **Recoloured at runtime.** Each sprite is drawn once, with a marked colour ramp that the game swaps per faction. Hand-drawn colour variants are not made. | 2026-12-12 |
| Recoloured region | The **whole hull**: the grey hull ramp becomes the faction ramp. | 2026-12-12 |
| Faction ramps | **Approved** as proposed, all Apollo, each replacing the hull steps `#394a50` `#819796` `#a8b5b2` `#c7cfcc` (darkest first): **Grey** (as drawn) · **Navy** `#172038` `#253a5e` `#3c5e8b` `#4f8fba` · **Cyan** `#3c5e8b` `#4f8fba` `#73bed3` `#a4dddb` · **Green** `#19332d` `#25562e` `#468232` `#75a743` · **Brown** `#341c27` `#4d2b32` `#7a4841` `#ad7757` · **Red** `#411d31` `#752438` `#a53030` `#cf573c` · **Purple** `#1e1d39` `#402751` `#7a367b` `#a23e8c` · **Pink** `#7a367b` `#a23e8c` `#c65197` `#df84a5`. Preview: [`Reference/Faction-Ramps.png`](Reference/Faction-Ramps.png). | 2026-12-12 |
| Aliens | An **enemy faction**, not neutral fauna. They need the same range of states as other factions' units. They **turn at 16 facings** like ships, and get art for **idle, attack, damaged and destroyed** (a death of their own, not the ships' explosion). | 2026-12-12 |

### Geometry and presentation

| Decision | Detail | Decided |
|---|---|---|
| Isometric tile | 2:1, **32 × 16 pixels**. Station footprints snap to this grid. | 2026-12-12 |
| Ship facings | **16 directions**, 22.5° apart in world space, so turning is smooth. Changed from 16 to 8 and back to 16 on the same day. The eight compass points are the existing art; the eight in-betweens are drafted from them (see "Missing directions"). Ships rebuilt as models (see "Relative sizes") render all 16 from the model instead. Every ship drawn with facings has all 16: Battleship, Carrier, Colonyship, Cruiser, Destroyer, Electronic Warfare, Freighter, Frigate, Miner, Probe, Tanker and the Fighter. | 2026-12-12 |
| World axes | **+X runs down-right on screen** (the D13/SE heading) and **+Y down-left** (D1/SW). Tile (x, y) is drawn 16·(x − y) px right of and 8·(x + y) px below tile (0, 0). | 2026-12-12 |
| View and zoom | **Drawn at the display's native resolution** (1920 × 1080 on the owner's laptop), and the player **zooms smoothly with the mouse wheel**. **Zoom 1.0 is the standard level**: 640 × 360 of world at least, scaled by the largest whole number that fits (×3 at 1920 × 1080). Sprite sizes are judged there, and it is as far in as the player can zoom. Zooming out goes much further, with the sprites scaled down, to a furthest level that shows **an area the size of the station field around the ship**: from the field's centre, the whole field. **The camera follows the ship at every level**, wherever it flies. At every level the view fills the display, showing more of space rather than black bars. A ship is drawn as its scaled-down sprite while it is readable, and **below a set size on screen as an icon** of its class, in its faction's colour. Replaces "640 × 360 at least, scaled by a whole number to the window", which [ADR-008](ADR/ADR-008-view-fills-the-window.md) built. Engineering: [ADR-009](ADR/ADR-009-smooth-zoom.md). | 2026-12-12 |

### Ships

| Decision | Detail | Decided |
|---|---|---|
| Drawn per ship and direction | **Idle** (engine off) and **engine start, loop and stop**. Everything else is shared or overlaid. | 2026-12-12 |
| Destroyed | **Shared explosions** in three sizes (small, medium, large) plus drifting debris, reused by every ship of that size. | 2026-12-12 |
| Damage | **Two stages**, as shared overlays placed on the hull. Light: sparks and thin smoke. Heavy: fire and thick smoke. | 2026-12-12 |
| FTL | Ships **arrive and leave by FTL jump**, shown with **one shared jump-in and jump-out effect** in the three sizes. It replaces the per-ship `FTL` animations in `Spaceship-Battleship` and `Spaceship-Cruiser-blur`. | 2026-12-12 |
| Shields | Ships have **shields**. A hit shows a **shared shield bubble** in the three sizes. | 2026-12-12 |
| Weapons | **Laser, mass driver ("mac gun"), missiles and space mines.** Each gets a projectile and a muzzle flash as separate sprites, not drawn into the ship. | 2026-12-12 |
| Class abilities | **Carrier** launches fighters; **Electronic Warfare** runs a radar sweep; **Tanker** refuels other ships; **Colony ship** deploys into a colony. | 2026-12-12 |
| Relative sizes | A **graded ladder** at 640 × 360, against the Frigate as drawn: Fighter ½×, Frigate, Miner and Probe 1×, Destroyer and Electronic Warfare 1¼×, Cruiser, Freighter and Tanker 1½×, Carrier and Colony ship 2×, Battleship 2½×. A ship that has to grow is **redrawn** at its size, never scaled. **Done:** measured as the hull's screen length at D3 (the Frigate 39 px), seven ships had to grow (Fighter ×2.8, Battleship ×2, Colony ship ×1.7, Destroyer ×1.4, Cruiser ×1.3, Tanker and Carrier ×1.2), and at the owner's choice they were **rebuilt as 3D models** of their drawings (rounded hull blocks, bridge, dome, stripe, vents, engine) and rendered at all 16 facings at their new length, with the usual engine tags and slices. The Freighter and the Miner, already models, were re-rendered smaller (×0.72 and ×0.67). The Frigate, the Electronic Warfare ship (within 5 % of its size) and the Probe stay as drawn. The owner's hand-drawn pixels of the seven rebuilt ships live on in git history. | 2026-12-12 |
| Ship icons | When a ship is too small on screen (below about 12 px), a **class glyph** replaces it: one small shape per class, in the faction's colour. Drawn: **`Art/Icons/Icon-ShipClass`**, 15 × 15, one frame per class tagged by its name (`Fighter`, `Probe`, `Frigate`, `Miner`, `Destroyer`, `ElectronicWarfare`, `Cruiser`, `Freighter`, `Tanker`, `Carrier`, `Colonyship`, `Battleship`), in the hull's grey steps so the faction recolour applies, with a `#151d28` outline. They grow with the class and do not turn. | 2026-12-12 |
| Ships built on the map | A ship under construction **appears in its shipyard** with a build overlay, then launches. | 2026-12-12 |
| Missing directions | Filled by **mirroring** where the mirror direction exists. The rest are **drafted from the owner's still facings and finished by Claude**, each ship with its own engine glow; the owner retouches as wanted. The 16-direction in-betweens follow the same rule. WSW and WNW are the W facing sheared 1 px in 5, ENE and ESE the E facing the same way; NNW, NNE, SSE and SSW are the NW, NE, SE and SW facings rotated (RotSprite-style, so only existing colours are used) and stretched to the ship's own proportions; each is cleaned by hand. On the Frigate the east side is mirrored from the west; on the other ships each in-between is drafted from the nearest facing on its own side. The Fighter's are drawn by hand, because at 16 px a rotation doesn't hold. Each in-between borrows the engine timing and glow of the facing it was drawn from. | 2026-12-12 |

### Art in `Art/`

The art in `Art/` is the owner's own work and the owner's copyright, made in Aseprite. It is unfinished.

| Decision | Detail | Decided |
|---|---|---|
| Art direction | **The starbase mockup, [`Reference/Starbase-Interface.png`](Reference/Starbase-Interface.png), is the style target**, and new art follows it. It sets colour and feel, not pixel sizes: it is not pixel art at game scale. **Stations** stand on dark metal decks with amber running lights, carry **red beacon masts** at deck corners and show **amber-lit windows**; stations that float in the mockup (rings, satellites, solar arrays, open docks) stay off decks. **Ships** are grey-white hulls with orange stripes and a blue engine glow. The scene also has **asteroids, an asteroid mining rig, a planet and a large starbase HQ** with hangar doors. Its HUD is a layout reference for when the interface is built, not a decision. | 2026-12-12 |
| Planet buildings | `Art/Structures` is **reworked into orbital station modules** on the 32 × 16 grid. **Nothing stands on ground:** FOB, Mine, PowerPlant and PowerStation, drawn on grass, concrete or road, now stand on a floating metal deck the size of their footprint, and shadows they cast fall on the deck only. | 2026-12-12 |
| Ship colours | Following the mockup, every ship's hull moved up the grey ramp to **grey-white**: `#202e37`→`#394a50`, `#394a50`→`#819796`, `#577277`→`#a8b5b2`, `#819796` and `#a8b5b2`→`#c7cfcc`, `#c7cfcc`→`#ebede9`; the `#151d28` outline stays. Each facing carries an **orange stripe** (`#e8c170`/`#de9e41`/`#be772b` by the shade under it) along its spine, from 30% to 75% of the way from `Engine_D<n>` to `Gun_D<n>`; the Fighter, at 16 px, has none. The **engine glow trails** 7 px further behind the engine (3 px on the Fighter) in the blue ramp, fading out. The hull stays on the grey ramp, so the faction recolour still applies; the stripe is not recoloured. | 2026-12-12 |
| Station decks | A **`Deck` layer** above `BG`: the footprint diamond in slate plating (`#394a50`, tile seams `#202e37`), a lit front lip, dark sides 5 px deep (9 px at 5×5) with a pair of amber running lights every 8 px, and amber dots along the back rims. Beacon masts are on a **`Beacons`** layer just above the deck, behind the station; window strips added on top are on **`Lights`**. On decks: FOB, Mine, PowerPlant, PowerStation, Fusionreactor, Biosphere, City, Depot, Refinery, Shipyard, Unknown, Spacestation, Shipyard1 and the Starbase. | 2026-12-12 |
| New art from the mockup | Drawn by Claude to the mockup, the owner retouches as wanted. **`Orbital-Starbase`**: the large HQ, 6×6 on a deck, with two glowing hangar doors, amber window strips, a chevron emblem and beacon masts. **`Orbital-MiningRig`**: an asteroid with a molten dig site that pulses over four 150 ms frames, and two rig modules on struts. **`Art/Environment`**: `Asteroid-Large`, `-Medium` and `-Small`, and `Planet`, an earth-like world with an atmosphere rim. They are generated from fixed seeds, lit from the top left like the rest of the art, and have no footprint. **Second batch:** `Orbital-Radar` (a 2×2 deck, a building with amber windows under a radar dish that turns a full circle in 16 frames), `Orbital-Greenhouse` (a 2×2 deck, a geodesic glass dome over green planting and a side module with teal windows), `Orbital-Habitat` (a 2×2 deck, a block with amber windows and a skylight) and `Orbital-Module` (a 1×1 deck, a small block with amber windows and a red beacon). They and the miner were modelled in 3D and rendered through the game's projection; none is placed in the MVP field. | 2026-12-12 |
| Remaining orbitals | Converted to the mockup: **PlasmaAccelerator** (the ring) carries amber bands every 40°; **Solarfield** is redrawn as a hub with four solar wings, blue cells on amber frames, a glint sweeping over six frames; **Tradeport** and **Colony** have amber windows and stripes; **Satellite**, **Defenseplatform1**, **Construction** and **Shipyard3** have red beacons and amber work lights on a `Lights` layer, placed on each frame's highest point; **Spacestation** and **Shipyard1** stand on 2×2 decks. Floating: the ring, Satellite, Solarfield, Tradeport, Colony, Construction, Shipyard3 and **Defenseplatform1** (settled: it stays a free turret). | 2026-12-12 |
| `Orbital-Aerostat` | **Reworked for space**: its sky and clouds are gone, the blue lens station keeps amber rim lights and a beacon, and it is a floating **1×1**. Replaces the open question. | 2026-12-12 |
| `Directional-*` sheets | The eight still sheets are **deleted**, at the owner's word; the `Spaceship-*` files replaced them, and the faction ramps they held are proposed again from Apollo. | 2026-12-12 |
| Asteroids | **Drifting obstacles**: they move slowly and block ships like a footprint does, simulated by the server. A sector has **one or two loose belts of 10–20 rocks**, drifting about a tile every 10 s; mining rigs sit at the belts' edges. Needs an engineering decision (an ADR) before it is built; the art is `Art/Environment/Asteroid-*`. | 2026-12-12 |
| Mining ships | The owner's second mockup, [`Reference/Mining-Fleet.png`](Reference/Mining-Fleet.png), is the reference for the mining ships. **`Spaceship-Miner`** joins the roster: a grey-white hull with an orange ore hopper and a segmented mining arm with orange joints, at 16 facings with the engine tags and slices like every ship (`Gun_D<n>` is the cutter head). **`Effect-MiningSpark`** (`Mine_Loop`) is the white-hot glow, sparks and rock chips drawn at the cutter head while it mines. Size 1×, beside the Frigate. | 2026-12-12 |
| Station states | Stations get **damaged** (shared overlays, sparks and smoke, like the ships' two stages), **destroyed** (the shared large explosion and debris, leaving a wrecked deck) and **under construction** (a scaffold deck with the station partly built). Aliens' states stay open. Drawn: **`Effect-StationDamage`** (48 × 64, `Light_Loop`: sparks, a thin smoke trail and a blinking warning light; `Heavy_Loop`: fire and a thick smoke column; the breach is at (24, 56), and the game may place several on a large station); **`Structure-Wreck-<a>x<b>`** (scorched, holed plating with its front corner torn down to bare girders, rubble, embers and smoke) and **`Structure-Scaffold-<a>x<b>`** (the back half plated and the front an open girder frame, scaffold poles, a crane lowering a plate, welding sparks and blinking lights), each at 2×2, 5×5 and 6×6, the deck sizes. A floating station leaves no wreck, only the explosion and debris; how a station's own sprite rises out of its scaffold is the renderer's to decide. | 2026-12-12 |
| Ship roster, first answer | **Freighter** and **Probe** (`Probe-Voyager1`) stay, and get 16 facings, the grey-white hull and the orange stripe. **Civilian, Dropship and `Spaceship-Unknown` are deleted** (git history keeps them), so the roster is Battleship, Carrier (with its Fighters), Colony ship, Cruiser, Destroyer, Electronic Warfare, Freighter, Frigate, Miner, Probe and Tanker. Done: both were single-facing drawings, so each was **rebuilt as a small 3D model and rendered at the 16 facings** through the game's projection, keeping its look. The Freighter is a tug pushing blue, green and red containers in a grey-white frame with orange rails; the Probe is a bus with a forward dish, a sensor boom and three legs. Each facing has `Idle_D<n>`, `Engine_D<n>_Start`/`_Loop`/`_Stop` and the `Pivot`/`Engine`/`Gun` slices, as the other ships do. | 2026-12-12 |
| Faction ramps, how | Claude **proposes eight ramps from Apollo only**, chosen to stay apart at game size, with a preview of the Frigate in each; the owner approves before anything depends on them. | 2026-12-12 |
| Portrait cinematics and cover art | **Dropped:** `Slipspace`, `Cover-Test4`, `Probe-Voyager2`–`4`, `Spaceship-Carrier1`/`2`. | 2026-12-12 |
| Superseded and duplicate files | **Deleted**, not archived; git history keeps them. The owner confirms which version of each set is current before anything is deleted. | 2026-12-12 |
| Storage | `.aseprite` files stay in **plain git**. No Git LFS. | 2026-12-12 |
| First asset through the pipeline | The **Frigate**. It goes from finished art to export to on screen before the other ships are finished. | 2026-12-12 |
| Animation tag names | `<State>_D<n>_<Phase>`, for example `Engine_D3_Start`, `Engine_D3_Loop`, `Engine_D3_Stop`, `Idle_D3`. A tag that doesn't vary by direction leaves out `_D<n>` (`Explode`, `JumpIn`). | 2026-12-12 |
| Direction numbering | **1 = SW, then clockwise in 22.5° steps**: 3 = W, 5 = NW, 7 = N, 9 = NE, 11 = E, 13 = SE, 15 = S. The even numbers are the in-betweens: 2 = WSW, 4 = WNW, 6 = NNW, 8 = NNE, 10 = ENE, 12 = ESE, 14 = SSE, 16 = SSW. The drawing guide `Art/Spaceships/8directiongraph` keeps the old 8-direction numbering (1 = SW, 2 = W, 3 = NW, 4 = N, 5 = NE, 6 = E, 7 = SE, 8 = S): old D<n> is D<2n − 1>. | 2026-12-12 |
| Palette | **Locked to Apollo** (46 colours). Every pixel in every file is an Apollo colour. Exempt: the drawing guides `8directionanimation`, `8directiongraph` and `Isometric Template`. Off-palette art was mapped to the nearest Apollo colour (CIEDE2000, lightness counted double so shading steps stay apart), with three recurring ramps mapped by hand: the engine glow onto the blue ramp, the aliens' mauve onto violet–purple–brown–tan, and the teal UI onto the blue ramp. | 2026-12-12 |
| Opacity | **Fully opaque.** No semi-transparent layers, cels or pixels; a see-through look is baked into opaque Apollo colours. | 2026-12-12 |
| Backdrop layer | The bottom layer is named **`BG`**, filled with `#090a14`, and is excluded on export. | 2026-12-12 |
| Points | Marked with **Aseprite slices**, one per direction: `Pivot_D<n>` (the hull's centre, also where damage overlays sit), `Engine_D<n>` (where the glow meets the hull) and `Gun_D<n>` (the nose). A 1 × 1 slice; the game reads its position from the exported JSON. | 2026-12-12 |
| Station footprint | Every station sprite in `Art/Orbitals` and `Art/Structures` has one slice **`Footprint_<a>x<b>`**: `a` tiles along +X, `b` along +Y. Its rectangle is the bounding box of the footprint's diamond, exactly 16·(a + b) × 8·(a + b) px and the same in every frame; the diamond's top corner is 16·b px in from its left edge. Placement and draw order are taken from it, and the bake fails a station without one. The sizes: **1×1** for the small floating orbitals and the Module's deck, **2×2** for Construction, PlasmaAccelerator, Shipyard3, MiningRig and every 2×2 deck (FOB, Fusionreactor, Mine, PowerPlant, Biosphere, City, Depot, Greenhouse, Habitat, Radar, Refinery, Shipyard, Shipyard1, Spacestation, Unknown), **5×5** for PowerStation, **6×6** for Starbase; the scaffold and wreck decks come at 2×2, 5×5 and 6×6. A floating station's diamond sits under its middle with the bottom corner on the sprite's lowest pixel; a station built on a deck has the deck's top face as its diamond. A size changes by renaming and redrawing the slice. | 2026-12-12 |
| Superseded ship art | Weapon and FTL frames drawn into ships, and `Spaceship-Cruiser-blur`, are **deleted**: the shared effects replace them. | 2026-12-12 |

### First playable

| Decision | Detail | Decided |
|---|---|---|
| MVP | **Fly one ship among stations.** Scope and engineering design in [`MVP-Flight.md`](MVP-Flight.md). | 2026-12-12 |
| MVP 2 | **Fight in a shared sky**: the Frigate against drones the server flies, with damage, shields, destruction and respawn, over a transport with delay. Scope and engineering design in [`MVP-Combat.md`](MVP-Combat.md). It is built in five steps, each merged on its own: entities and the world snapshot, orders and drones, damage, prediction and smoothing, then the effects. | 2026-12-12 |
| MVP 3 | **One sector, many pilots, over QUIC**: the server stays in the executable and the owner plays with one client, now over MsQuic on localhost; a headless measurement run fills the sector with simulated players so the server's ceiling is measured before a target is set; a safe zone round the Starbase with PvP elsewhere; factions in their colours, the player Navy and the drones Red. Scope and engineering design in [`MVP-Network.md`](MVP-Network.md). | 2026-12-13 |
| MVP ship | The **Frigate**, the first asset through the pipeline. Its SE frame durations (then D7, now D13), which were 7 ms each, were set to 100 ms in `dbc9e52`. | 2026-12-12 |
| MVP controls | **Keyboard only, throttle and turn.** W raises and S lowers a set speed, which the ship holds with no key down. A and D turn the nose through the 16 facings, left and right on screen: the first 22.5° step comes at once, then one every 45 ms while held. The ship always flies where its nose points, with no drift. The arrow keys do the same as WASD, and **Space fires**. Gamepad later. Replaces "8-way with inertia", the same day. | 2026-12-12 |
| MVP braking | **S slows the ship to a stop; there is no reverse.** A head-on collision also stops it. Replaces drag, the same day. | 2026-12-12 |
| MVP weapon | **The laser.** Shots fly from the gun along the ship's facing, any of the 16, and stop on a station with the `Hit` effect. They do no damage. The server simulates them ([ADR-007](ADR/ADR-007-server-laser.md)). The laser art has 8 directions; a shot on an in-between facing is drawn with whichever neighbour is nearer on screen. | 2026-12-12 |
| Ships and stations | **One plane.** Ships fly among stations and are drawn behind or in front of them by footprint. **Ships cannot enter a station's footprint.** | 2026-12-12 |
| MVP field | **48 × 48 tiles** of stations in open space. There is no wall: the ship flies on past the field in any direction. Replaces "with a soft wall at the edge". | 2026-12-12 |
| Window | The client **starts in borderless fullscreen**; F11 switches to a window. | 2026-12-12 |
| Backdrop | **Procedural stars** on `#090a14`, generated from a fixed seed in Apollo colours, and **one planet per sector** (`Art/Environment/Planet`) at a fixed place behind everything, moving slower than the stations (parallax), as in the mockup's corner. Replaces "no backdrop art". The planet is not drawn in the game yet. | 2026-12-12 |
| Frame durations | **No frame shorter than 20 ms**; `Tools/BakeSprites.py` rejects one, and CI runs that check. The Colonyship's D1/D13 `Idle` frame (D1/D7 before the move to 16 directions) goes from 1000 ms to 100 ms; its D16/D14 copies already last 100 ms. | 2026-12-12 |

---

## 2. Open

These have come up and are not decided. Don't build on them until they move to §1.

- **Sectors.** How many there are, and how long an FTL charge-up takes (§1 settles what a sector is and how ships travel). A safe zone **starts at 12 tiles** from its starbase's deck and is tuned by feel (2026-12-13, [`MVP-Network.md`](MVP-Network.md) §4). Whether one server process hosts every sector or one each is open too.
- **Genre details.** Which resources there are, the research tree and what building costs (§1, Core of play).
