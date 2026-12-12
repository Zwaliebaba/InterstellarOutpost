# MVP 1 — Fly a ship among stations

The first playable build: **one ship, flown with the keyboard, through a small patch of space with stations in it.** It exists to prove the whole path from `.aseprite` to pixels on screen (ADR-001's bake, a D3D12 sprite renderer, the isometric projection, the 8-direction animation conventions) before anything game-shaped is built on it.

This document is a working draft between the owner and Claude. Each section is marked:

- **Settled** — the owner decided it; it carries the date. Where it is game-wide it also lives in [`Design.md`](Design.md).
- **Proposed** — Claude's recommendation, not yet accepted. It becomes settled when the owner says so. The engineering parts become an ADR in the commit that builds them (AGENTS.md §6).
- **Open** — needs an owner answer before the part that depends on it is built (§10).

Everything already settled in [`Design.md`](Design.md) applies and is not repeated: 640 × 360 internal resolution at whole-number scale, 2:1 tiles of 32 × 16, 8 directions numbered 1 = SW clockwise, the `Pivot_D<n>`/`Engine_D<n>`/`Gun_D<n>` slices, the `Idle_D<n>` / `Engine_D<n>_Start|Loop|Stop` tags, Apollo palette, full opacity.

---

## 1. Scope

**In** (settled 2026-12-12 unless marked):

| | |
|---|---|
| Ship | **One Colonyship**, player-controlled. *Open: see Q1.* |
| Controls | **8-way keyboard input with inertia** (§4). |
| Animation | Idle, engine start, loop and stop, in all 8 directions, from `Spaceship-Colonyship.json`. |
| Objects | **A handful of orbitals**, placed on the tile grid, animated where their art is (§5). *Proposed.* |
| Camera | Follows the ship (§6). *Proposed.* |
| Backdrop | `#090a14` with procedural single-pixel stars (§6). *Proposed, Q6.* |

**Out**, explicitly: weapons, projectiles, shields, damage, explosions, FTL, faction recolouring (the ramps are still open in `Design.md`), other ships, AI, collision, HUD/UI, audio, menus, saving, networking, gamepad (Q7). Each of those has art or a settled design line already; none of them is needed to prove the path.

---

## 2. Coordinate spaces — *proposed*

Three spaces, each with its own suffix in names (R6), converted in exactly one place (`IsoProjection`, §8).

| Space | Unit | Suffix | Origin and axes |
|---|---|---|---|
| World | one tile edge | `…World`, speeds `…TilesPerSecond` | Continuous `float`. **+X runs screen down-right (D7), +Y runs screen down-left (D1).** |
| Tile | whole tiles | `…Tiles` | `floor` of world. Where station footprints snap. |
| Screen | internal pixels (640 × 360) | `…Pixels` | Top-left of the internal image, +Y down. |

The window has a fourth space, window pixels, but only the upscale pass (§7) touches it.

**Projection** (world → screen, before the camera offset):

```
screenXPixels = (xWorld - yWorld) * 16
screenYPixels = (xWorld + yWorld) * 8
```

**The 8 directions are evenly spaced in world space**, 45° apart. Because of the 2:1 projection, the screen's N/E/S/W are the world diagonals and the sprites' 2:1 diagonals are the world axes:

| Dir | Screen | World unit vector | Screen pixels per tile travelled |
|---|---|---|---|
| D1 | SW | ( 0, +1) | 17.9 |
| D2 | W | (−1, +1)/√2 | 22.6 |
| D3 | NW | (−1,  0) | 17.9 |
| D4 | N | (−1, −1)/√2 | 11.3 |
| D5 | NE | ( 0, −1) | 17.9 |
| D6 | E | (+1, −1)/√2 | 22.6 |
| D7 | SE | (+1,  0) | 17.9 |
| D8 | S | (+1, +1)/√2 | 11.3 |

The last column matters: **at a constant world speed the ship crosses the screen twice as fast sideways as vertically.** That is what makes the plane read as receding into the screen, and it keeps distances honest against station footprints. The alternative, constant *screen* speed, flattens the illusion and makes the ship cover more world ground vertically than horizontally. I recommend world speed.

---

## 3. Drawing a sprite at a world position — *proposed*

For an entity at `positionWorld` drawn with frame `f` of a sprite whose current direction is `n`:

```
anchorPixels = Round(Project(positionWorld) - cameraPixels)          // one rounding, §6
cellPixels   = anchorPixels - Pivot_D<n> + frames[f].offset           // canvas coordinates cancel
```

`Pivot_D<n>` and `frames[f].offset` are both in the sprite's canvas coordinates (ADR-001), so no other conversion exists. The pivots are why changing direction doesn't make the hull jump. In the Colonyship they range over x 29–34 and y 27–31 across the 8 directions, so drawing from the canvas centre would visibly jump by up to 5 px.

Orbitals have no pivot slice today (Q3).

---

## 4. Flight — *settled in principle 2026-12-12, figures proposed*

**Input to heading.** Keys are read in **screen terms**, because that is how the player sees it. W/↑ = D4 (N), D/→ = D6 (E), S/↓ = D8 (S), A/← = D2 (W); two adjacent keys give the diagonal (W+D = D5, S+D = D7, S+A = D1, W+A = D3). Opposite keys cancel. No key pressed means no thrust.

**Model**, run at a fixed **60 Hz** tick:

1. **Turning.** When the input heading differs from the ship's facing, the facing steps one direction toward it, the short way round, every `TURN_STEP_MS`. A reversal (D1 → D5) passes through three intermediate facings, so the turn is visible rather than a snap. A tie (exactly opposite) turns clockwise.
2. **Thrust.** While any direction key is held, the ship accelerates along its **current facing** at `THRUST_TILES_PER_SECOND_SQ`, so a turn carves a curve instead of side-slipping.
3. **Speed cap.** Speed is clamped to `MAX_SPEED_TILES_PER_SECOND`.
4. **Drag.** With no input, velocity decays by `DRAG_PER_SECOND` (exponential) and is zeroed below a threshold, so the ship comes to rest. *Open: Q5. Strict Newtonian drift with a brake key is the alternative.*

Initial figures, for tuning by feel. They live in one tuning header, not scattered:

| Constant | Start value | Feel at 640 × 360 |
|---|---|---|
| `TURN_STEP_MS` | 90 | Full reversal ≈ 0.36 s |
| `THRUST_TILES_PER_SECOND_SQ` | 6 | ≈ 0.7 s to full speed |
| `MAX_SPEED_TILES_PER_SECOND` | 4 | Crosses the screen sideways in ≈ 7 s |
| `DRAG_PER_SECOND` | 1.5 | Coasts from full speed to rest in ≈ 3 s |

**Engine animation.** The facing and the thrust state drive the tags:

```
Idle_D<n> ──thrust on──▶ Engine_D<n>_Start ──ends──▶ Engine_D<n>_Loop (repeats)
    ▲                                                        │
    └────────ends──── Engine_D<n>_Stop ◀──thrust off─────────┘
```

- **Facing changes while the engine runs:** jump to `Engine_D<m>_Loop` of the new facing and keep the elapsed loop time modulo its length. Replaying Start on every 90 ms turn step would never reach the loop.
- **Facing changes while idle or stopping:** show `Idle_D<m>`. If thrust is on, start `Engine_D<m>_Start`.
- **Thrust returns during Stop:** go straight to `Engine_D<n>_Start`. There is no reverse-play.
- **Idle is a still.** Its frame is shown for as long as the ship is idle, whatever its duration. *But see Q2: in the Colonyship that same frame opens the Start tag, so its 1000 ms duration delays thrust.*

Animation time advances with the **render** clock, not the simulation tick. It is presentation, and it keeps whole-millisecond frame durations exact at any refresh rate.

---

## 5. Objects in space — *proposed*

Eight to twelve orbitals, hand-placed in code for the MVP (no level format yet), on whole tiles inside a **48 × 48 tile** field, a diamond 1536 × 768 pixels across, about 2½ × 2 screens. Ones that animate as a whole-sheet loop without tags, so the MVP plays them with no per-object logic:

- **Animated:** `Orbital-Solarfield`, `Orbital-Biosphere`, `Orbital-City`, `Orbital-Depot`, `Orbital-PlasmaAccelerator`, `Orbital-Defenseplatform1`.
- **Still:** `Orbital-Spacestation`, `Orbital-Satellite`, `Orbital-Tradeport`.

They do nothing: no collision, no interaction. **The ship and the stations share one plane**, so the ship passes in front of a station when nearer the viewer and behind it when further. *Open: Q4.*

**Depth order.** Every sprite sorts by its anchor's `xWorld + yWorld` (equivalently, screen Y of the anchor), back to front. Ties break on `xWorld − yWorld`, then on a stable entity id, so two sprites never flicker in order. This single-point sort is correct for objects one tile across, which all MVP orbitals are. **It is known to be wrong for footprints larger than a tile**, where a ship beside a long station can be sorted behind its near end. That is solved when multi-tile stations arrive (footprint-box ordering), not in the MVP.

**Field edge.** At the edge of the field, thrust outward is ignored and the outward velocity component is zeroed. That's a soft wall, with no visual for now. *Open: Q8.*

---

## 6. Camera and backdrop — *proposed*

**Camera.** Locked to the ship's anchor, centred in the 640 × 360 image. Both the camera and every sprite are positioned from the **same** `Round()` of the same projected values, so the ship never jitters by a pixel relative to the world. A smoothed (lagging) camera is deliberately left out. It puts the camera and the ship on different sub-pixel phases, which shows up as a 1-pixel shimmer on a pixel-art ship. It can return later with the camera snapped and the ship drawn relative to it. The camera is clamped so it never shows beyond the field plus half a screen.

**Rendering interpolation.** The simulation ticks at 60 Hz, and presentation interpolates position between the last two ticks by the fraction of a tick elapsed, then rounds. That keeps motion even on 120/144 Hz displays without changing the tick.

**Backdrop.** Clear to `#090a14`, the `BG` colour every sprite was drawn against. Over it go **single-pixel stars** in Apollo greys and blues, scattered from a fixed seed into **two parallax layers** at 0.25× and 0.5× camera motion, each snapped to whole pixels. There is no backdrop art in `Art/`, and code-generated stars stay on palette without any. *Open: Q6.*

---

## 7. Rendering — *proposed; becomes ADR-002 when built*

This is the decision AGENTS.md R12 asks for. It is proposed here so the owner sees it with the design; the ADR is written in the commit that builds it.

- **Internal target:** a 640 × 360 `B8G8R8A8_UNORM` render target. Everything in §3–§6 is drawn into it at 1:1.
- **Sprites:** instanced quads with one instance per sprite carrying the cell's integer pixel position, its texture rectangle and its texture index. The pixel shader fetches with **`Texture2D.Load` on integer texel coordinates. No sampler exists in the sprite path**, so filtering cannot creep in from one draw to the next. Texels with alpha 0 are `discard`ed. There is **no blending and no depth buffer**: ADR-001 guarantees every texel is fully opaque or fully transparent, and draw order comes from the CPU sort (§5).
- **Textures:** one per sprite file (ADR-001), bound as an SRV array in a descriptor table and indexed by the instance's texture index, so the sorted list stays one draw call however the sprites interleave.
- **Upscale:** a full-screen triangle into the back buffer at the largest whole scale `k` with `640k ≤ width` and `360k ≤ height`, centred, with black bars around it. It uses `Load` again (`pixel / k`), so it isn't a filter either. At 1920 × 1080, `k = 3`; at 2560 × 1440, `k = 4`; at 3840 × 2160, `k = 6`. The window cannot be resized below 640 × 360.
- **Window:** windowed at a 1920 × 1080 client area, resizable, with **F11** for borderless fullscreen. Flip-model swap chain, `B8G8R8A8_UNORM`, vsync on.
- **Shaders:** `SpritesVS/PS.hlsl` and `UpscaleVS/PS.hlsl`, compiled into the executable (AGENTS.md §2).

---

## 8. Code shape — *proposed; recorded as an ADR when the solution is created*

```
InterstellarOutpost.slnx
├── Engine/        static library, namespace Engine
│   ├── Window, GraphicsDevice, SwapChain                 Win32 + D3D12 (ComPtr, R12)
│   ├── DdsTexture             reads ADR-001's legacy 128-byte header, B8G8R8A8 only, rejects anything else
│   ├── SpriteSheet            reads the version-1 JSON sidecar; small hand-written JSON reader (R14)
│   ├── SpriteAnimator         plays a tag: frame lookup by elapsed ms, loop or hold
│   ├── SpriteRenderer         §7: internal target, instance buffer, upscale
│   ├── IsoProjection          §2: the only place world ↔ screen happens
│   ├── Keyboard               key state sampled once per tick
│   └── Shader/                SpritesVS.hlsl, SpritesPS.hlsl, UpscaleVS.hlsl, UpscalePS.hlsl
├── Game/          Windows executable, namespace Game
│   ├── Ship, ShipFlight       §4 model, tuning constants in FlightTuning.h
│   ├── ShipEngineAnimation    §4 state machine: picks tags, knows nothing about D3D
│   ├── Orbital, Starfield, Camera
│   └── GameMain               the fixed-tick loop and the render call
├── EngineTests/   namespace EngineTests
└── GameTests/     namespace GameTests
```

`Direction` (D1–D8, with its world vector and the `_D<n>` tag/slice suffix) is an **engine** type. It is a property of the art conventions, not of the game. `Ship` is a game type (R9).

**Where the sprites come from at runtime.** The `Game` project runs `Tools/BakeSprites.py` as a pre-build step into `$(SolutionDir)x64\Sprites\`, the path ADR-001 already uses. The game loads from `..\Sprites\` beside its `x64\<Config>\` output. That makes Python 3.12+ a build-machine requirement, not a dependency of the game, which ADR-001 and R14 allow. ADR-001 left this point open, and this closes it.

**Tests worth writing first**, because each guards a silent failure:

- `IsoProjection`: round trip, and each Dn world vector projecting onto the screen direction in §2.
- Key combination → direction, for all 16 combinations including cancellations.
- Turning: short way round, and the tie rule.
- `ShipEngineAnimation`: every transition in §4.
- `DdsTexture`: rejects a wrong pixel format or mip count.
- `SpriteSheet`: parses a small hand-written sidecar, including a `null` frame.

---

## 9. Done means

The MVP is done when all of these hold on the owner's machine, in Debug and Release:

1. The window opens at 1920 × 1080 showing the 640 × 360 image at ×3, with no sub-pixel softness. A screenshot's 3 × 3 blocks are each a single colour.
2. The Colonyship starts idle, facing D1, at the field centre.
3. All 8 key combinations fly the 8 directions. Turns step through the intermediate facings, and the hull doesn't jump between facings.
4. Engine start, loop and stop play per direction. Turning while thrusting doesn't restart the start animation.
5. The ship drifts and comes to rest after the keys are released.
6. The ship passes visibly **in front of** a station when south of it and **behind** it when north of it.
7. The camera follows with no relative jitter between ship and world, at 60 Hz and on a high-refresh display if available.
8. Animated orbitals loop at their art's frame durations.
9. The checkers that exist pass, the test suites run, and no third-party code is linked.

---

## 10. Open questions for the owner

**Q1 — Which ship.** `Design.md` names the **Frigate** as the first asset through the pipeline, and you chose the **Colonyship** for this MVP. That choice was made on my description of the art *before* the latest pull, when the Frigate looked incomplete. After the pull both ships have all 8 directions, all tags and all slices, and the same 64 × 64 canvas, so this design works for either unchanged. Keep the Colonyship (and update that `Design.md` row), or go back to the Frigate?

**Q2 — Two timing defects in the ship art** (the bake passes both; nothing checks durations):
- **Colonyship D1 and D7:** the `Idle_D<n>` frame lasts **1000 ms** and is also the first frame of `Engine_D<n>_Start`. The engine therefore takes **1.15 s** to light in those two directions, against 0.3–0.6 s in the others. Should the Idle frame be shortened to match the others (100 ms)? Or should Start stop sharing the Idle frame?
- **Frigate D7:** every frame lasts **7 ms**, so Start/Loop/Stop run 28/91/28 ms against roughly 300/1200/400 ms in the other directions. That looks like a slip.

Should `BakeSprites.py --check` also reject frame durations below some floor, for example 20 ms?

**Q3 — Orbital anchors.** Orbitals have no slices. To place them on the grid and sort them, each needs a point where its footprint sits. I'd propose an `Anchor` slice (1 × 1, the centre of its base on the 32 × 16 grid), the same mechanism as `Pivot_D<n>`. Until you add them, the MVP would guess the canvas centre, which will look slightly off in the depth order.

**Q4 — Ships and stations on one plane?** In §5 a ship can pass behind a station. The alternative is ships flying "above" everything and always drawn on top. That's simpler, never wrong-looking, but flatter. Which reads right for this game?

**Q5 — Drag.** Should the ship come to rest by itself (§4), or drift forever with a separate brake key?

**Q6 — Backdrop.** Are procedural stars acceptable for the MVP? Or do you want to draw a backdrop or nebula layer in Aseprite?

**Q7 — Gamepad.** Is keyboard only acceptable for the MVP? XInput is in the Windows SDK, so adding a stick later is cheap.

**Q8 — Field.** Is a 48 × 48 tile field with an invisible soft wall acceptable?
