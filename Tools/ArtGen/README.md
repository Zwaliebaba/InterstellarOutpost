# ArtGen: the scripts behind Claude's sprites

Every sprite Claude drew or reworked is reproduced by the scripts in this folder. They are Lua run through the
Aseprite command line, driven by one Python script. Like everything under `Tools/`, they never ship and are not
bound by R14.

```powershell
python Tools\ArtGen\Generate.py --list      # the recipes and the files each one writes
python Tools\ArtGen\Generate.py --verify    # regenerate into a temporary folder and compare the baked output with Art/
python Tools\ArtGen\Generate.py ships       # regenerate one recipe straight into Art/
python Tools\ArtGen\Generate.py             # regenerate everything into Art/
```

**Palette.** Everything here draws in VGA's default 256 colours (`Design.md`, "Palette"). `Vga.lua` holds the
palette and the table that converted the Apollo art, and maps one file or a folder in place. No recipe runs it any more:
it converted the owner's Apollo originals while conversions still read them from git.

Aseprite must be installed. Set `ASEPRITE` if it is not at `C:\Program Files\Aseprite\Aseprite.exe`.

`--verify` is the check that the scripts still match what is committed. It bakes both sets with `Tools/BakeSprites.py`
and compares the DDS and JSON byte for byte. On 2026-12-13 all 53 sprites reproduced exactly, after the conversion
to VGA as before it.

## The 3D models

`RenderModels.lua` is a small ray tracer. Each model in `Models/` is a list of simple shapes, each with its size,
position and colour ramp:

- `rbox`, a rounded box
- `box`
- `cylf`, a cylinder along the ship
- `cylz`, an upright cylinder
- `sphere`
- `rod`
- `dish`, a paraboloid on any axis
- `ringz`, a flat upright ring, such as the Starbase's
- `torus`, a ring on any axis, optionally painted in bands that a `phase` turns, such as the PlasmaAccelerator's

For every pixel, the renderer casts the isometric ray (screen x = X − Y, screen y = (X + Y) / 2 − Z) into the shapes.
It shades the nearest hit by its surface normal into five-step ramps: underside, shade side, lit side, top
and highlight.

- **Ships** (Frigate, Electronic Warfare, Battleship, Carrier, Colonyship, Cruiser, Destroyer, Tanker, Freighter,
  Miner, Probe, Fighter) are in
  ship coordinates: `f` forward, `r` right, `z` up, in world units, 16 to a tile. The renderer draws them at the 64
  facings (`Neuron::DirectionVector`; `FACINGS` in `RenderModels.lua`) and writes:
  - the `Idle_D<n>` and `Engine_D<n>_Start`/`_Loop`/`_Stop` tags
  - the `Pivot`, `Engine` and `Gun` slices
  - the engine plume, hidden wherever the hull is nearer the viewer
  A model may set `stripeHalf` (how wide the orange stripe runs, default 1.1) and `glowCone` (a plume that tapers
  from a wide nozzle, as the Frigate's and the Electronic Warfare ship's do). A station may set `seams`: a pixel where
  a nearer block overlaps goes one step darker, so stacked blocks read apart (the power buildings and the Fusionreactor). The `energy` material is a glowing
  geodesic shield whose lattice and core brighten with a part's `pulse` (0 to 1), as on the Fusionreactor's dome.
- **Stations** have `mode = "station"`: all 28 buildings, the Starbase among them, are models (the `stations` and
  `starbase` recipes). They are in world coordinates from the footprint's top corner, and render one view, or a few
  frames when animated. `Deck.lua` then puts the decked ones on a deck; the others float. A station may set `pad`
  (columns added on both sides, for one that reaches past its footprint), `down` (rows added below it),
  `frameDurations` (one per `On` frame) and `backdrop(img, project, state, frame)`, which paints what it stands in
  front of on a layer of its own (the MiningRig's asteroid, from `Rock.lua`). A part may carry `windows`, a grid of lit
  windows on its walls (`{cell along, cell up, lit fraction along, lit fraction up, z0 =, z1 =, flicker = frame}`), or
  `paint(x, y, z)`, which names a material for each point of it (the Solarfield's cell grid and glint).

### Station states

Every station renders the eight states of [`Design/StationStates.md`](../../Design/StationStates.md) as tags, after its
own `On` animation: `Dark`, `Damaged1` to `Damaged5`, `Destroyed`, and `PowerUp` if it has one. The renderer works
them out from the same parts, so a model only says where damage strikes and which of its parts behave specially:

| Model setting | What it does |
|---|---|
| `breaches` | Five points `{X, Y, Z}`, in the order damage spreads. Required for states. Each becomes a `Breach_<n>` slice, where the game puts the damage overlays, and the wounds of the stages are centred on them. |
| `darkFrames` | The seconds of each `Dark` frame (default one frame of 1 s). The Starbase has two, so its awake beacon blinks. |
| `powerUp` | `{frames = n, duration = s}`: a `PowerUp` tag in which the lights wake in order, the lowest first. |
| `damageScale` | How big the wounds are. Default: 0.45 for a 1 × 1 building, otherwise `max(0.7, (a + b) / 8)`. |

| Part flag | What it does |
|---|---|
| `light = true` | The part is a light, whatever its material. Amber, glint, white, red lamps, hot, glass, energy and teal parts are lights already. |
| `lit = false` | The part is paint, not a light: it stays as it is when the power goes. |
| `wake = 0 to 1` | When in `PowerUp` the light comes on (default: red lamps first, then by height; domes and glows last). |
| `darkBlink = true` | The light stays on in the first `Dark` frame. |
| `fragile = true` | The part breaks off as damage grows (dishes, thin rods and small lamps are fragile already). |

What each state does: **Dark** turns every light to its unlit colour (amber to dark grey, red lamps to a dead red, hot
to rust, glass and domes to cold glass) and stops the animation. **Damaged 1 to 5** add, round the breaches, mottled
scorch, then holes with the girders behind them, then torn-away chunks whose girders show only on the outer shell; lights
go out by a seeded hash, more at each stage, and stages 3 to 5 flicker over two frames. From stage 3 the fragile parts
break off, and from stage 4 the dishes go. Stage 5 keeps only the red lamps. **Destroyed** is the deepest of all, every
light off and the rest scorched. Every state but `On` shows the model's first frame, so nothing turns. The lights,
holes and girders all take colours already in use: `unlit`, `coldglass`, `soot`, `rust` and `deadlamp` are the new ramps.

`Deck.lua` makes the deck in three kinds for a building with states: lit, unlit (for `Dark`, `Damaged4`, `Damaged5`
and the first half of `PowerUp`) and torn (for `Destroyed`: unlit, scorched, its front corner broken away to girder
stubs).

To look at a change quickly, `RenderModels.lua` takes `only`, a comma-separated list of tags, and renders one frame of
each instead of the whole sheet:

```powershell
& "C:\Program Files\Aseprite\Aseprite.exe" -b --script-param model=Starbase --script-param only=Damaged4,Destroyed `
  --script-param out=$env:TEMP\look.aseprite --script Tools\ArtGen\RenderModels.lua
```

To change a ship, edit its model and run `Generate.py ships`. Lengths follow the size ladder in `Design/Design.md`
(Relative sizes).

## The other scripts

| Script | What it makes |
|---|---|
| `Iso.lua` | Library: isometric boxes, face rectangles and lines, and a new sprite with its `BG` layer. |
| `Rock.lua` | Library: procedural asteroids and the planet. |
| `Environment.lua` | The asteroids and the planet. |
| `StationStates.lua` | The `Structure-Scaffold-*` and `Structure-Wreck-*` decks. |
| `StationDamage.lua` | `Effect-StationDamage` (48 × 64, breach at (24, 56)) and, with `small=1`, `Effect-StationDamage-Small` for 1 × 1 buildings (24 × 38, breach at (12, 34)): the `Light_Loop` and `Heavy_Loop` overlays the game puts on a building's `Breach_<n>` slices, each with a `Breach` slice for its anchor. |
| `Icons.lua` | `Icon-ShipClass` and `Effect-MiningSpark`. |
| `Selection.lua` | `UI-Selection`: the selection bracket and the order marker, in the VGA colours of the sample screen's cyan and white. |
| `Hud.py` | `UI-Hud`, the HUD's pieces, each colour the VGA one of its Apollo original. Python only: it writes the `.aseprite` itself, checks every colour against the 256, and needs no Aseprite. |
| `Deck.lua` | Puts a station on a lit deck the size of its footprint, in three kinds for a building with states. |
| `FactionRamps.lua` | The faction ramp preview, `Design/Reference/Faction-Ramps.png`. It is not a recipe. Its picture shows the Battleship as it was before the size ladder. |
| `ShipSheet.lua` | A contact sheet of ships at chosen facings, for looking. |

**Conversions.** Until 2026-12-13 three recipes reworked the owner's original drawings, read from git: four structures
(`8c3ee13e~1`), seven more stations put on decks (`2dc2eb25~1`) and the remaining orbitals (`7ab072c8~1`), with
`Accents.lua` and `Orbitals.lua`. They went when all 18 of those buildings became models for their states
(`Design/StationStates.md` §0, item 3); the drawings live on in git history.
