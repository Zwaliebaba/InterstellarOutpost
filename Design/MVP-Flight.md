# MVP 1 — Fly a ship among stations

The first playable build: **one Frigate, flown with the keyboard, through a small field of space stations.** It exists to prove the whole path from `.aseprite` to pixels on screen before anything game-shaped is built on it: ADR-001's bake, a Direct3D 12 sprite renderer, the isometric projection, the 8-direction animation conventions and the station footprints.

Each part is marked:

- **Settled** — the owner decided it, with the date. Game-wide decisions are also recorded in [`Design.md`](Design.md).
- **Proposed** — the engineering design, written by Claude and reviewed with the owner. Each proposed part becomes an ADR in the commit that builds it (AGENTS.md §6). Proposed engineering is open to change until then. The settled decisions are not.

Everything already settled in [`Design.md`](Design.md) applies and is not repeated here:

- the 640 × 360 internal resolution at whole-number scale;
- 2:1 tiles of 32 × 16;
- the 16 directions, numbered 1 = SW clockwise (64 since 2026-12-13, ADR-028: old D<n> is D<4n − 3>, and so are the direction numbers below);
- the `Pivot_D<n>`, `Engine_D<n>` and `Gun_D<n>` slices;
- the `Idle_D<n>` and `Engine_D<n>_Start|Loop|Stop` tags;
- the `Footprint_<a>x<b>` slices;
- the Apollo palette and full opacity (both lifted on 2026-12-13, ADR-025).

---

## 1. Scope — *settled 2026-12-12*

| | |
|---|---|
| Ship | **One Frigate** (`Spaceship-Frigate`), player-controlled. The Frigate is also the first asset through the pipeline in `Design.md`. |
| Controls | **Keyboard only**: W/S raise and lower the speed, A/D turn through the 16 facings, Space fires; the arrow keys do the same as WASD (§4). |
| Braking | **S** slows the ship to a stop. With no key held the speed holds. |
| Weapon | **The laser** (§4a): shots stop on stations, with no damage. |
| Animation | Idle, engine start, loop and stop, in all 16 directions. |
| Stations | A hand-placed field of stations of footprint **1×1, 2×2 and 5×5** (§5). The ship flies **on the same plane** as the stations and **cannot enter their footprints**. |
| Field | **48 × 48 tiles** of stations in open space, with no wall (`Design.md`, MVP field). |
| Backdrop | `#090a14` with **procedural stars** (§6). |

**Out:** the other weapons, shields, damage, explosions, FTL, faction recolouring (the ramps are still open), other ships, AI, HUD and UI, audio, menus, saving, networking and gamepad.

### Art fixes before the build — *settled 2026-12-12, owner's to make*

- **Frigate D7** (D13 since the move to 16 directions): every frame lasted 7 ms. **Fixed on master in `dbc9e52`**: 100 ms frames, so Start, Loop and Stop now run 400, 1300 and 400 ms, in line with the other directions.
- **Colonyship D1 and D13** (D1 and D7 before the move to 16 directions): the `Idle_D<n>` frame lasts 1000 ms and is also the first frame of `Engine_D<n>_Start`, which delays the engine start by a second. **The owner sets it to 100 ms**, as in the other directions. The MVP doesn't need this ship, but the fix is decided. The SSW and SSE facings drawn from these two already last 100 ms.
- **Bake rule:** `Tools/BakeSprites.py` **rejects any frame shorter than 20 ms**, naming the file and frames. In force; the shortest frame in any sprite is 25 ms.

---

## 2. Coordinate spaces — *proposed*

There are three spaces, each with its own name suffix (R6). They are converted in exactly one place, `IsoProjection` (§8).

| Space | Unit | Suffix | Definition |
|---|---|---|---|
| World | one tile edge | `…World`; speeds `…TilesPerSecond` | Continuous `float`. **+X runs screen down-right (D13), +Y screen down-left (D1)**, as in the `Footprint` convention. |
| Tile | whole tiles | `…Tiles` | `floor` of world. Station footprints start on whole tiles. |
| Projected | internal pixels | `…Pixels` | The world projected onto the 640 × 360 plane, before the camera. Integer after the one rounding in §3. |

The camera turns projected pixels into **screen pixels** (the 640 × 360 image) by subtracting its integer position. Only the upscale pass (§7) knows about **window pixels**.

**Projection.** Tile (x, y) lands 16·(x − y) px right of and 8·(x + y) px below tile (0, 0):

```
projectedXPixels = (xWorld - yWorld) * 16
projectedYPixels = (xWorld + yWorld) * 8
```

**The 16 directions are evenly spaced in world space**, 22.5° apart. The odd ones are the compass points the keys give; each even one lies halfway between its neighbours (c = cos 22.5° ≈ 0.924, s = sin 22.5° ≈ 0.383):

| Dir | Screen | World unit vector | Screen px per tile travelled |
|---|---|---|---|
| D1 | SW | ( 0, +1) | 17.9 |
| D2 | WSW | (−s, +c) | 21.4 |
| D3 | W | (−1, +1)/√2 | 22.6 |
| D4 | WNW | (−c, +s) | 21.4 |
| D5 | NW | (−1,  0) | 17.9 |
| D6 | NNW | (−c, −s) | 13.6 |
| D7 | N | (−1, −1)/√2 | 11.3 |
| D8 | NNE | (−s, −c) | 13.6 |
| D9 | NE | ( 0, −1) | 17.9 |
| D10 | ENE | (+s, −c) | 21.4 |
| D11 | E | (+1, −1)/√2 | 22.6 |
| D12 | ESE | (+c, −s) | 21.4 |
| D13 | SE | (+1,  0) | 17.9 |
| D14 | SSE | (+c, +s) | 13.6 |
| D15 | S | (+1, +1)/√2 | 11.3 |
| D16 | SSW | (+s, +c) | 13.6 |

On screen the in-between directions are not halfway in angle: WSW, WNW, ENE and ESE sit 11.7° off the horizontal, and NNW, NNE, SSE and SSW 50.3° off it. The art follows the world headings, so the hull points where the ship flies.

**The ship moves at a constant world speed, not a constant screen speed.** On screen, it therefore crosses sideways twice as fast as it moves vertically. This is the isometric illusion working as intended: the station footprints obey the same projection, so the ship covers the same world distance past a 5×5 station whichever way it flies. A constant screen speed would make the ship cover 2× more ground flying N/S than E/W, and the plane would stop reading as a plane. To keep this from feeling wrong, **speeds are tuned on the fastest screen axis (E/W)** so sideways flight never looks too fast. N/S then reads as flying "into" the screen, which is the depth cue we want. This is checked by feel in §9.

---

## 3. Placing a sprite — *proposed*

**Ships.** A ship at `positionWorld`, facing direction `n`, showing frame `f`:

```
anchorPixels = Round(Project(positionWorld))               // integer projected pixels
cellPixels   = anchorPixels - cameraPixels - Pivot_D<n> + frames[f].offset
```

The pivot and the frame offset are both in canvas coordinates (ADR-001), so they cancel without conversion. The pivots are why the hull doesn't jump when the ship turns. The Frigate's range over x 29–36 and y 27–31 across the 16 directions, so drawing from the canvas centre would jump by up to 5 px.

**Stations.** A station whose footprint starts at tile (x0, y0) covers `[x0, x0 + a) × [y0, y0 + b)` in world space. The footprint's top corner is world (x0, y0). In the sprite, that corner is at canvas pixel `(rect.x + 16·b, rect.y)` of the `Footprint_<a>x<b>` slice. So:

```
anchorPixels = Project(x0, y0)                              // integer: whole tiles project to whole pixels
cellPixels   = anchorPixels - cameraPixels - (rect.x + 16*b, rect.y) + frames[f].offset
```

`Round()` is one function, round-half-up, used for every entity and for the camera. There is no other rounding in the draw path.

---

## 4. Flight — *settled 2026-12-12, then changed the same day to throttle and turn; figures and details proposed*

**Input.** W/↑ raises the set speed and S/↓ lowers it. A/← turns the nose left on screen, which is counter-clockwise and down the art's numbering (D1 → D16 → D15). D/→ turns it right (D1 → D2). Opposite keys cancel. Space is the trigger (§4a). Keys are sampled once per tick, and the client sends them to the server as a command (ADR-007).

**Model**, at a fixed **60 Hz** tick:

1. **Turning.** While a turn key is held, the facing steps one direction (22.5°) at once, then one more every `TURN_STEP_MS`. A tap is one step. A reversal takes eight steps, about 0.32 s.
2. **Throttle.** W raises the set speed by `THRUST_TILES_PER_SECOND_SQ` up to `MAX_SPEED_TILES_PER_SECOND`, and S lowers it by `BRAKE_TILES_PER_SECOND_SQ` down to zero. There is no reverse. With neither held, the speed holds.
3. **Flight along the nose.** The velocity is the facing's unit vector times the set speed. There is no drift, so a turn changes the course on the tick it lands.
4. **Blocking** (§5) zeroes the velocity component into the obstacle, so the ship slides along it at that component's speed. If nothing is left to slide along — the nose is straight into a face, or into a corner — the ship has stopped, and the set speed drops to zero with it.
5. **The engine burns while the set speed is above zero.** In space nothing keeps a ship moving but its engine; this is what the engine animation shows.

Starting values, tuned by feel. They live in one header, `FlightTuning.h`:

| Constant | Start | Intent at 640 × 360 |
|---|---|---|
| `TURN_STEP_MS` | 45 | One 22.5° step. Full reversal ≈ 0.32 s: eight steps, the first at once |
| `THRUST_TILES_PER_SECOND_SQ` | 6 | W: ≈ 0.7 s from a stop to full speed |
| `BRAKE_TILES_PER_SECOND_SQ` | 8 | S: 0.5 s from full speed to a stop |
| `MAX_SPEED_TILES_PER_SECOND` | 4 | E/W ≈ 90 px/s: crossing the screen sideways takes ≈ 7 s |
| `SHIP_HALF_EXTENT_TILES` | 0.4 | Frigate collision square, 0.8 × 0.8 tiles |

**Engine animation:**

```
Idle_D<n> ──speed > 0──▶ Engine_D<n>_Start ──ends──▶ Engine_D<n>_Loop (repeats)
    ▲                                                        │
    └────────ends──── Engine_D<n>_Stop ◀──speed 0────────────┘
```

- **The facing changes while the engine runs:** play `Engine_D<m>_Loop` of the new facing, at the elapsed loop time modulo the new loop's length. Restarting Start on every 45 ms turn step would never reach the loop.
- **The facing changes while idle or stopping:** show `Idle_D<m>`, or `Engine_D<m>_Start` if thrust is on.
- **Thrust returns during Stop:** play `Engine_D<n>_Start` from the beginning.
- **Idle is a still.** Its single frame is held, whatever its duration.

Animation time follows the render clock, not the tick. It is presentation, and frame durations stay exact in milliseconds at any refresh rate.

---

## 4a. Laser — *settled 2026-12-12; figures proposed; recorded in [ADR-007](ADR/ADR-007-server-laser.md)*

**Firing.** With Space held, the server fires once at once, then every `LASER_COOLDOWN_TICKS`. A shot starts `LASER_MUZZLE_TILES` ahead of the ship along its facing, which is where the art's `Gun_D<n>` slice projects to within a few pixels. It flies straight along that facing at `LASER_SPEED_TILES_PER_SECOND`.

**Ending.** A shot that reaches a station footprint stops there and plays `Hit` once, just short of the face. A shot that has flown `LASER_LIFETIME_TICKS` simply ends, wherever it is. Shots pass through ships, and nothing takes damage.

**Drawing.** `Effect-Laser` is a 32 × 32 canvas drawn round its centre. Its art has 8 directions in the old numbering. A shot on a compass point loops its own `Fly_D<n>`. A shot on an in-between heading loops whichever neighbour is nearer on screen (ADR-007). The Fly animation loops on the shot, interpolated between ticks like the ship. `Muzzle` plays once at the ship's `Gun_D<n>` slice when the server reports a shot, following the ship as it moves. `Hit` plays once where the shot stopped. Shots and hits enter the draw order (§5) as points in the world, so a shot passing behind a station is hidden by it.

| Constant | Start | Intent |
|---|---|---|
| `LASER_COOLDOWN_TICKS` | 12 | Five shots a second with Space held |
| `LASER_SPEED_TILES_PER_SECOND` | 16 | Four times the ship's top speed |
| `LASER_LIFETIME_TICKS` | 45 | 0.75 s: a range of 12 tiles, about two-thirds of the screen's width |
| `LASER_MUZZLE_TILES` | 1.0 | The Gun slice, measured on the Frigate: within 5 px on all 16 facings |
| `LASER_HIT_STANDOFF_TILES` | 0.1 | Keeps the hit's draw-order point outside the station |

---

## 5. Stations, blocking and draw order — *proposed*

**The field.** The stations are hand-placed in code for the MVP; there is no level format yet. They sit on whole tiles inside the 48 × 48 field, and no two footprints overlap. The set is chosen to exercise every footprint size, and to keep animation per-object logic free (whole-sheet loops without tags):

- **6×6:** `Orbital-Starbase`, the HQ from the sample screen.
- **5×5:** `Structure-PowerStation`. One large station, the real test of draw order.
- **2×2:** `Orbital-PlasmaAccelerator`, `Structure-Fusionreactor`, `Orbital-Biosphere`, `Orbital-City`, `Orbital-Depot`, `Orbital-MiningRig` (animated); `Structure-PowerPlant`, `Orbital-Spacestation` (still). All but the PlasmaAccelerator and the MiningRig stand on decks.
- **1×1:** `Orbital-Solarfield`, `Orbital-Defenseplatform1` (animated); `Orbital-Satellite`, `Orbital-Tradeport` (still).

**Blocking.** For collision and ordering, the ship is an axis-aligned **world-space square** of half-extent `SHIP_HALF_EXTENT_TILES` centred on its position. Each tick, the ship moves on X, then on Y. A move that would overlap a footprint is cut at the footprint's edge, and that velocity component is zeroed, so the ship slides along walls and corners. Nothing else stops the ship: space has no edge. A square rather than a circle is deliberate: **it keeps every footprint, the ship's included, a disjoint axis-aligned rectangle**, which the draw order below relies on.

**Draw order.** Every drawn object has a world footprint rectangle. For each pair whose screen rectangles overlap:

- **A is drawn before B** if `A.maxX ≤ B.minX` or `A.maxY ≤ B.minY`: A is further from the viewer along an axis.
- If **both** directions hold, A and B are separated diagonally across the view (one is up-left of the other's up-right). Disjoint vertical prisms in that position cannot occlude each other, so their real pixels don't overlap, and any order is correct. They are left unconstrained.

The constraints are sorted topologically (Kahn). Among the objects that are free to go next, the lowest `minX + minY` comes first, then the lowest entity id, so the result is deterministic and doesn't flicker. Disjoint rectangles on one plane always admit a consistent order. If a cycle ever appears, it is broken at the lowest `minX + minY` in debug output. At MVP counts (about 15 objects), the pairwise pass is trivial.

This replaces the single-point sort of the first draft, which was wrong for any footprint larger than one tile. It works for the 5×5 station today and for station modules later.

**Field edge.** None. The first draft had a soft wall here; the owner removed it, and the ship flies on past the field.

---

## 6. Camera and backdrop — *proposed*

**Camera, with no pixel jitter.** The camera leads the ship slightly in its direction of travel, so the player sees more of where they are heading:

```
lookaheadPixels  ← smoothed toward Project(velocityWorld) * LOOKAHEAD_SECONDS   (critically damped, ~0.4 s)
cameraPixels     = shipAnchorPixels + Round(lookaheadPixels) - (320, 180)
```

The camera is built from the ship's already-rounded anchor plus a separately rounded offset. So the ship's position on screen is `(320, 180) − Round(lookaheadPixels)`: it changes only when the rounded lookahead changes, never because the ship and the camera round differently. At constant velocity the lookahead settles, and the ship sits perfectly still on screen while the world scrolls. During acceleration it slides by whole pixels to its new rest point. This is what the first draft dismissed as impossible: smoothing and pixel snapping together, without shimmer. The camera follows the ship wherever it goes; it is not clamped to the field. `LOOKAHEAD_SECONDS` starts at 0.5 and lives in `FlightTuning.h`.

**Interpolation.** The simulation runs at 60 Hz. For drawing, positions are interpolated between the last two ticks by the elapsed tick fraction, then rounded once (§3). That keeps motion even on 120/144 Hz displays.

**Backdrop.** Clear to `#090a14`, the colour of the `BG` layer the art was drawn against. On top go single-pixel stars in Apollo greys and blues, scattered from a fixed seed in two layers that move at 0.25× and 0.5× of the camera, each snapped to whole pixels. The layers tile on a 640 × 360 period, repeated across a larger view, so stars cover any camera position and any view.

---

## 7. Rendering — *built; recorded in [ADR-002](ADR/ADR-002-sprite-renderer.md)*

This is the renderer decision R12 asks for. ADR-002 is the record; this section is kept as the design it came from.

- **API:** Direct3D 12 from the Windows SDK only (R14): `d3d12.h`, `dxgi1_6.h`, `wrl/client.h`. There is no Agility SDK and no `d3dx12.h`, so barriers, heaps and copy footprints are written by hand, the copy layout from `ID3D12Device::GetCopyableFootprints`. **Minimum: feature level 11_0 and Shader Model 6.0**, checked at start-up with `CheckFeatureSupport(D3D12_FEATURE_SHADER_MODEL)`. If either is missing, the game shows a clear message box rather than failing. In Debug, the D3D12 debug layer is enabled when it is installed.
- **Frames:** two frames in flight, one fence, and per-frame command allocators and instance buffers.
- **Internal target:** `B8G8R8A8_UNORM`, the size of the view: 640 × 360 at least, more on a display of another shape (ADR-008). Everything in §3–§6 is drawn into it at 1:1.
- **Sprites:** instanced quads, with one instance per sprite. Each instance holds the cell's integer screen position and size, its texel rectangle and its texture index. **The pixel shader fetches with `Texture2D.Load` on integer texel coordinates; no sampler exists anywhere in the sprite path**, so filtering cannot vary from draw to draw. Texels with alpha 0 are `discard`ed. There is **no blending and no depth buffer**: every texel is fully opaque or fully transparent (ADR-001), and the order comes from §5.
- **Textures:** one per sprite file (ADR-001), as SRVs in one shader-visible descriptor table. The shader indexes it with `NonUniformResourceIndex(textureIndex)`, so the whole sorted list is **one draw call** however the textures interleave.
- **Upscale:** a full-screen triangle into the back buffer at the largest whole scale `k` with `640k ≤ width` and `360k ≤ height`. *Changed the same day ([ADR-008](ADR/ADR-008-view-fills-the-window.md)):* the view is `⌈width / k⌉ × ⌈height / k⌉`, so the image covers the window with no bars, overhanging by less than one scaled pixel. It also uses `Load` (`pixel / k`), so this pass isn't a filter either. 1920 × 1080 gives ×3, 2560 × 1440 gives ×4, and 3840 × 2160 gives ×6. The client area can't be made smaller than 640 × 360. *Changed again the same day ([ADR-009](ADR/ADR-009-smooth-zoom.md)):* the scale is the player's zoom, resampled sharp bilinear when enlarging and box-filtered when shrinking; zoom 1.0 is exactly the layout above.
- **Window:** **starts in borderless fullscreen** on its monitor, ×3 on a 1920 × 1080 display (settled 2026-12-12). **F11** toggles to a resizable window, which opens at the largest whole multiple of 640 × 360 that fits the monitor's work area: ×2 on a 1920 × 1080 monitor, whose work area the taskbar makes shorter than 1080. The process is per-monitor DPI aware, so window pixels are display pixels. The swap chain is flip-discard `B8G8R8A8_UNORM` with vsync on.
- **Shaders:** `SpritesVS.hlsl`, `SpritesPS.hlsl`, `UpscaleVS.hlsl` and `UpscalePS.hlsl` in `Engine/Shader/`. They are **Shader Model 6.0, compiled by `FXCompile` items**, which Visual Studio runs through `dxc` when SM 6 is selected. `dxc` ships with the Windows SDK. The output goes to `Engine/CompiledShader/<Name>.h` as `g_<Name>` byte arrays (AGENTS.md §2).

---

## 8. Solution and code shape — *built; recorded in [ADR-003](ADR/ADR-003-solution-layout.md), then replaced*

> **Replaced on 2026-12-12**, once the game was settled as an MMO. The code is now six libraries split by layer and by client or server side ([ADR-004](ADR/ADR-004-client-server-libraries.md)), three NuGet packages are allowed ([ADR-005](ADR/ADR-005-nuget-packages.md)), and flight runs on a server inside the client's process ([ADR-006](ADR/ADR-006-in-process-server.md)). What follows is the MVP's layout as first built, kept for its reasoning; where it disagrees with those ADRs, they win.

Built with one change to the proposal below: **Game is a static library and the executable is a third project, `InterstellarOutpost`**, so that `GameTests` can link the game's rules. ADR-003 has the layout as built.

### Visual Studio 2026 files, MSBuild only

Every build file is a standard Visual Studio 2026 file, the kind the IDE creates and edits through its property pages. There is no CMake, no `Directory.Build.props`, no custom `.targets`, and no NuGet.

```
InterstellarOutpost.slnx              Visual Studio 2026 XML solution; x64 only; Debug and Release
Engine/Engine.vcxproj (+ .filters)    Static library   (ConfigurationType StaticLibrary)
Game/Game.vcxproj (+ .filters)        Static library   (built: was the executable in this proposal)
InterstellarOutpost/InterstellarOutpost.vcxproj (+ .filters)   Windows executable (Application, SubSystem Windows)
EngineTests/EngineTests.vcxproj (+ .filters)   Native unit test DLL, Microsoft C++ Unit Test Framework
GameTests/GameTests.vcxproj (+ .filters)       Native unit test DLL, Microsoft C++ Unit Test Framework
```

Every `.vcxproj` states the following, identically in Debug and Release (AGENTS.md §3, R16):

| Property | Value | Switch |
|---|---|---|
| `PlatformToolset` | `v145` | Visual Studio 2026 |
| `WindowsTargetPlatformVersion` | `10.0` | latest installed Windows SDK |
| `LanguageStandard` | `stdcpplatest` | `/std:c++latest`. Settled 2026-12-12: the owner keeps it over the stable `stdcpp23` that VS 2026 18.12 added. |
| `ConformanceMode` | `true` | `/permissive-` |
| `WarningLevel` / `TreatWarningAsError` | `Level4` / `true` | `/W4 /WX` |
| `FloatingPointModel` | `Precise` | `/fp:precise` |
| `EnableEnhancedInstructionSet` | `AdvancedVectorExtensions2` | `/arch:AVX2` |
| `PrecompiledHeader` | `Use`, `pch.h` | |
| `MultiProcessorCompilation` | `true` | `/MP` |

Debug and Release differ only in the properties §3 lists. Output goes to the Visual Studio defaults (`$(SolutionDir)x64\$(Configuration)\`, intermediates under each project's `x64\`), all covered by `.gitignore`.

- **Engine** links nothing. The libraries it needs, `d3d12.lib`, `dxgi.lib` and `dxguid.lib`, are listed in **InterstellarOutpost**'s `AdditionalDependencies`, and in `EngineTests`'.
- **Game** has a `ProjectReference` to Engine and adds `$(SolutionDir)Engine` to its include path (AGENTS.md §3). **InterstellarOutpost** references both.
- **Tests** reference the project they test and run under `vstest.console.exe`. Both suites landed with real tests, so neither has a `SuiteSmoke` placeholder.
- **The sprite bake is a `PreBuildEvent` on the executable**, the standard Build Events property page: `python "$(SolutionDir)Tools\BakeSprites.py" --out "$(SolutionDir)x64\Sprites"`. It takes about 0.5 s for all 63 sprites. At run time the game loads from `..\Sprites\` relative to its executable. This closes the point ADR-001 left open. It makes Python 3.12+ a requirement for building, not for the game, which R14 allows for tools.

### Code

```
Engine/          namespace Engine
  pch.h, WindowsHeaders.h    WindowsHeaders.h is the one owner of NOMINMAX / WIN32_LEAN_AND_MEAN etc. (AGENTS.md §4)
  Window                     Win32 window, resize, F11 borderless, minimum client size
  GraphicsDevice             adapter, device, queue, fence, frames in flight, feature check
  SwapChain                  flip-discard swap chain, resize
  DdsTexture                 ADR-001 legacy 128-byte header; B8G8R8A8, 1 mip; rejects anything else
  SpriteSheet                reads the version-1 JSON sidecar with a small hand-written JSON reader (R14)
  SpriteAnimator             plays a tag: frame by elapsed ms, loop or hold
  SpriteRenderer             §7: internal target, instance buffer, descriptor table, upscale
  IsoProjection              §2: the one place world ↔ projected pixels happens; Round()
  Direction                  D1..D16: world vector, screen name, "_D<n>" suffix, turn-step helper
  DrawOrder                  §5: pairwise constraints and topological sort over world rectangles
  Keyboard                   key state, sampled once per tick
  Shader/                    SpritesVS.hlsl, SpritesPS.hlsl, UpscaleVS.hlsl, UpscalePS.hlsl
Game/            namespace Game
  FlightTuning.h             every number in §4 and §6
  FlightInput                §4 keys to a direction
  ShipFlight                 §4 model and blocking (built: the ship's state lives here, with no separate Ship type)
  ShipEngineAnimation        §4 state machine: picks tags, knows nothing about D3D
  StationField               §5 placement and footprints (built: a placement table, with no separate Station type)
  Camera, Starfield          §6
  FlightScene                ties the above together: tick, interpolation, draw order, sprite instances
InterstellarOutpost/
  Main.cpp                   wWinMain, fixed 60 Hz loop, render call (built: moved out of Game, see above)
```

`Direction` and `DrawOrder` belong to the **engine**, because they describe the art conventions and the projection, not the game. `ShipFlight` and `StationField` are game types (R9). Filters are functional (`Rendering`, `Sprites`, `Platform`, `Input`, `Math`, `Shader`, and in Game `Flight`, `World`, `Presentation`), with each `.h` in the same filter as its `.cpp`.

**First tests**, each guarding a silent failure:

- `IsoProjection`: each Dn projects onto its screen direction; a station's top-corner anchor matches its footprint slice.
- Input: all 16 key combinations map to the right direction, including the cancellations.
- `Direction`: turn steps go the short way, and exact reversals turn clockwise.
- `DrawOrder`:
  - ship north of the 5×5 station → drawn first;
  - ship along its south-east and south-west faces → drawn after;
  - diagonal pair → unconstrained;
  - deterministic ties.
- `ShipFlight`: blocking slides along walls and corners and never ends inside a footprint, and nothing holds the ship inside the field.
- `ShipEngineAnimation`: every transition in §4.
- `DdsTexture`: rejects a wrong format or mip count.
- `SpriteSheet`: parses a hand-written sidecar, including a `null` frame and a footprint slice.

---

## 9. Done means

On the owner's machine, built through the solution in Debug and Release, run and looked at:

1. On a 1920 × 1080 display, borderless fullscreen, as the game starts, shows the 640 × 360 image at ×3, with no softness: in a screenshot, every 3 × 3 block is one colour. On a display of any other shape there are no black bars: more of space shows, at the same sharpness.
2. The Frigate starts idle at the field centre, facing D1.
3. A and D turn the nose through all 16 facings, a step at a time, and the hull doesn't jump. W and S raise and lower the speed, the ship holds it with no key down, and it always flies where its nose points.
4. Engine start, loop and stop play in every direction. Turning while moving doesn't restart Start.
5. S brings the ship to a stop, and it doesn't reverse.
6. The ship can't enter any station or leave the field; it slides along them.
7. Flying round the 5×5 PowerStation, the ship is drawn behind it on the north side and in front of it on the south side, with no wrong frame at any corner.
8. With the camera's lookahead, the ship never shimmers by a pixel against the world, at 60 Hz and on a high-refresh display.
9. E/W flight doesn't feel too fast, and N/S flight doesn't feel sluggish. If it does, the tuning in §4 changes, not the model.
10. Space fires the laser from the gun in every facing: the flash sits on the gun, shots fly straight, pass behind stations where they should, and stop on a station with the hit effect.
11. The tests run and pass, the checkers that exist pass, and nothing third-party is linked.
