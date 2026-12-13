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
palette and the table that converted the Apollo art, maps one file or a folder in place, and is run by `Generate.py`
on every original it reads from git, so the conversions start from VGA too.

Aseprite must be installed. Set `ASEPRITE` if it is not at `C:\Program Files\Aseprite\Aseprite.exe`. The conversions
also need `git`, because they read their inputs from history.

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
- **Stations** (Radar, Greenhouse, Habitat, Module, PowerStation, PowerPlant, Fusionreactor) have `mode = "station"`. They are in world coordinates from the
  footprint's top corner, and render one view, or a few frames when animated. `Deck.lua` then puts them on a deck,
  except the PowerStation and the Starbase, which float.

To change a ship, edit its model and run `Generate.py ships`. Lengths follow the size ladder in `Design/Design.md`
(Relative sizes).

## The other scripts

| Script | What it makes |
|---|---|
| `Iso.lua` | Library: isometric boxes, face rectangles and lines, and a new sprite with its `BG` layer. |
| `Rock.lua` | Library: procedural asteroids and the planet. |
| `MiningRig.lua`, `Solarfield.lua`, `Environment.lua` | The mining rig, the solar field, the asteroids and the planet. |
| `StationStates.lua` | The `Structure-Scaffold-*` and `Structure-Wreck-*` decks. |
| `StationDamage.lua` | `Effect-StationDamage`. |
| `Icons.lua` | `Icon-ShipClass` and `Effect-MiningSpark`. |
| `Selection.lua` | `UI-Selection`: the selection bracket and the order marker, in the VGA colours of the sample screen's cyan and white. |
| `Hud.py` | `UI-Hud`, the HUD's pieces, each colour the VGA one of its Apollo original. Python only: it writes the `.aseprite` itself, checks every colour against the 256, and needs no Aseprite. |
| `Deck.lua` | Puts a station on a lit deck the size of its footprint. |
| `Accents.lua` | Amber windows and red beacon masts, per station. |
| `Orbitals.lua` | Conversion: the orbitals' amber bands, lights and beacons, and the Aerostat out of its sky. |
| `FactionRamps.lua` | The faction ramp preview, `Design/Reference/Faction-Ramps.png`. It is not a recipe. Its picture shows the Battleship as it was before the size ladder. |
| `ShipSheet.lua` | A contact sheet of ships at chosen facings, for looking. |

**Conversions.** These scripts rework the owner's original drawings. `Generate.py` feeds them the art from the git
revision just before each conversion, so a rerun never stacks on its own output:

| Revision | What it converted |
|---|---|
| `8c3ee13e~1` | Four structures |
| `2dc2eb25~1` | Seven more stations put on decks |
| `7ab072c8~1` | The remaining orbitals |

Never run them on the files in `Art/`.
