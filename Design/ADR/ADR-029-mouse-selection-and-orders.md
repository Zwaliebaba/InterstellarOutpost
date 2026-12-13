# ADR-029 — The mouse: screen to world, picking by opaque pixels, selection, and `OrderRequest`

**Status:** accepted, 2026-12-13. Step 4 of MVP 4 ([`MVP-Mining.md`](../MVP-Mining.md) §5, §7, §9). Built on ADR-002's internal image, ADR-009's zoom and upscale pass, ADR-010's snapshot, ADR-021's HUD and ADR-024's Miners and `FlightServer::OrderMiner`. It replaces ADR-024's Debug test key.

## Context

`MVP-Mining.md` §5 settles what the mouse does: a left-click selects an own Miner, Shift adds or removes one, a left-click on anything else clears; a right-click on a rock gives each selected Miner a `MineOrder` on it, and on the Starbase a `DockOrder`. Picking finds what is under the cursor in reverse draw order and tests a sprite's opaque pixels, not its rectangle. A selected Miner wears a bracket and an order shows a brief marker. A new `OrderRequest` carries a ship id and an order; the server checks it and drops and counts anything else. It leaves these to the step:

- where screen to world lives, and how it follows the zoom and the upscale pass;
- where the opaque pixels come from, and what they cost;
- how picking sees exactly what was drawn;
- how the HUD will claim a click before the world does, when it has something to click (step 5);
- the bracket's and the marker's art and where they are drawn;
- what `OrderRequest` looks like on the wire, and when an order takes effect;
- what happens to the selection when a Miner is destroyed.

## Decision

### Input: `Neuron::Mouse`, fed by the window

**`NeuronClient/Mouse.h`** keeps the cursor's position in the client area, and per button whether it is down, whether it was **pressed since the frame last looked**, where the cursor was at the press and whether Shift was held then. `Window` feeds it from `WM_MOUSEMOVE`, `WM_LBUTTONDOWN`/`UP` and `WM_RBUTTONDOWN`/`UP` (the cursor as signed 16-bit client coordinates, Shift from `MK_SHIFT`); the frame loop reads the presses and calls `EndFrame()`. Three rules keep a click that was not meant for the game out of it:

- **A press counts only while the window has the keyboard focus.**
- **The click that activates the window is eaten** (`WM_MOUSEACTIVATE` answers `MA_ACTIVATEANDEAT` in the client area). It brings the window to the front and does nothing else, so coming back to the game never clears a selection or sends an order.
- **Losing focus forgets every press** (`ReleaseAll`), as it already did for the keyboard.

A press is acted on where it happened, not where the cursor is when the frame reads it. Two presses of one button in one frame keep the second: at 60 frames a second that is two clicks within 17 ms.

### Screen to world, in one place

The forward path was already in one place: a world point projects (`Project`), rounds to the art-pixel grid (`RoundToPixel`) and is placed in the view by the camera's top-left; the upscale pass then maps view pixel `v` to window pixel `v × windowPixelsPerArtPixel + offset` (ADR-009). **`NeuronClient/ViewLayout.h` now holds both directions beside each other**:

- `ViewToWindowPixels` and `WindowToViewPixels`, the upscale pass and its inverse;
- `ViewPixelUnder(layout, windowPixel)`, the art pixel a window pixel shows, from the window pixel's centre;
- `WorldToWindowPixels(layout, cameraTopLeft, world)` and `WindowToWorld(layout, cameraTopLeft, windowPixels)`, the whole path and its inverse.

`WorldToWindowPixels` is the anchor's path before its one rounding, so the pair are exact inverses. `ScreenToWorldAndBackRoundTripsAtEveryZoomAndWindow` round-trips world points and window points through both at 1920 × 1080, 2560 × 1440, 1366 × 768 and 1921 × 1081, at zooms 1, 0.73, 0.5, 0.31 and 0.1 and three cameras; `ScreenToWorldFollowsTheUpscalePass` checks a worked example at ×3 and that `ViewPixelUnder` names the art pixel the upscale pass filled, on an odd window and zoomed out to 1.2 window pixels an art pixel.

### Pick masks: one bit a pixel, from the texels the GPU draws

**`Neuron::SpritePickMask`** holds, for every cell of a sprite sheet, one bit a pixel: set where the texel's alpha is not zero, which is exactly what `SpritesPS.hlsl` draws rather than discards. Since the owner allowed translucency ([ADR-025, full colour and alpha](ADR-025-full-color-and-alpha.md)), a texel is drawn at its straight alpha and discarded only at zero, so **a translucent texel, however faint, is part of the pick shape**: what is drawn at all can be clicked. It is built on the CPU by `SpriteAsset::Load` from the `DdsTexture` it already parsed, before upload, so the mask and the texture are the same bytes. Frames map to cells as the sheet's do, so frames the bake deduplicated share a mask. Rows are padded to whole bytes. `IsOpaque(frame, x, y)` is asked in **canvas coordinates** (the frame's offset applied), and `OpaqueBounds(frame)` gives the rectangle of a frame's drawn pixels, which is what the bracket goes round. `Build` refuses a texture of a different size from the one the sheet names, and a cell that reaches outside it.

**Masks are built for the sprites that can be picked**: the Miner, the three rock sizes and the Starbase. Nothing else asks for one.

### Picking reads the list drawing drew

`FlightScene::Render` already gathered each frame's sprites into one list and ordered it with `ComputeDrawOrder`. **That list now carries, for each sprite, what it is to a click**: a `Game::DrawnSprite` with its `PickTarget` (`OwnMiner` and its ship id, `Rock` and its rock id, `Starbase`, or `None`), its mask, its frame and its canvas origin in view pixels. The scene keeps that list, the back-to-front order, the `ViewLayout` and the camera of the frame it last drew. A click is tested against **those**, so it picks what the player saw, never a list rebuilt by a second path that could disagree with it.

**`Game::Pick`** (`GameApp/Picking.h`) walks the order **front to back** (the back-to-front order reversed) and returns the first sprite of a kind the click looks for whose mask has the art pixel under the cursor. Kinds it is not looking for, sprites with no mask and transparent pixels let the click fall through to what is behind:

- **A left-click looks for own Miners and rocks.** A Miner is selected; a rock in front of a Miner stops the click there, so it clears the selection rather than selecting a ship the player cannot see.
- **A right-click looks for rocks and the Starbase.** Miners are not in the list, so a Miner flying in front of a rock does not swallow the order meant for the rock.

Other players' ships, drones, the own Frigate and every other station are `None` and never picked (§5).

### Selection

**`Game::Selection`** is a list of the own Miners' ship ids, in the order they were chosen: `Click(minerId, shift)` applies §5's table (0 for "nothing under the cursor"), and `Select`, `Toggle` and `Clear` are there for the HUD's Miner rows to call (step 5). Two rules the table did not say:

- **Shift + a left-click on nothing keeps the selection.** Shift means "change the selection by this"; a near miss should not throw it away.
- **A Miner that is no longer among the own Miners of the last snapshot is dropped** (`DropMissing`, each snapshot). A destroyed Miner comes back as a new ship id (ADR-024), so a selection that kept the old id would order a ship that no longer exists.

`RouteClick` joins `Pick`, `Selection::Click` and `OrdersFor`: a right-click on a rock makes one `OrderRequest` a selected Miner with `MineOrder{rock}`, on the Starbase one with `DockOrder`, and on nothing, or with nothing selected, none. **The selection is not changed by a right-click.**

### The HUD claims first

`FlightScene::Click` asks `HudClaimsClick(cursor, button, shift)` before the world. It answers yes on any HUD panel (`Hud::HitTest`, ADR-030), and a click it claims never reaches picking. A left-click on a Miner's row in the Miners panel goes to `Selection::Click` with that Miner's id, exactly as a click on its sprite would, so Shift toggles there too; any other click on a panel is swallowed.

### The bracket and the marker

**`Art/UI/UI-Selection.aseprite`**, generated by `Tools/ArtGen/Selection.lua`, is one 24 × 9 frame with two slices:

- **`SelectionBracket`**, 9 × 9 with a nine-patch centre of its middle pixel: four L-shaped corners in pale cyan `#7ddfff` with white `#e3e3e3` points. The game draws only the corners, each at its corner of the selected Miner's `OpaqueBounds`, one pixel clear of them (`BRACKET_GAP_PIXELS`), and nothing between, so the bracket fits every facing's shape.
- **`OrderMarker`**, 13 × 7: a ring on the ground's 2:1 diamond in `#7ddfff` and `#00beff`, with white points.

The colours are the sample screen's selection cyan, the colour it outlines the chosen tab and fleet card with and brackets the minimap in (`Design.md`, Art direction; `HUD.md` §4). Both are opaque, over a `BG` layer of `#000000`, and use none of the four hull greys that faction recolour reserves (`#454545`, `#929292`, `#b6b6b6`, `#cacaca`; ADR-018, ADR-027). They were drawn in Apollo (`#a4dddb`, `#73bed3`, `#ebede9` over `#090a14`) and are in VGA's 256 colours since the palette became that (ADR-027): `Tools/ArtGen/Vga.lua` maps those to `#7ddfff`, `#00beff`, `#e3e3e3` and `#000000`, and the art holds the VGA ones. A translucent glow like the sample screen's would now be allowed and is left for a later pass. The art is a file of its own rather than more slices of `UI-Hud.aseprite`, so step 5, which adds to that file, does not conflict with this one in a binary.

**Both are drawn in the world's pixels, after the world and before the HUD**, so they scale with the zoom as the ships do and the HUD stays over them. **The marker shows for `ORDER_MARKER_MS` (500 ms) of render time**, centred on the rock and following it as it drifts; on the Starbase, centred where it was clicked (`WindowToWorld` of the cursor), since the Starbase does not move.

### On the wire: `OrderRequest`

**`OrderRequest{shipId, order}` is `MessageKind::OrderRequest` (5), ten bytes**: the kind, the ship id (uint32), the order's kind (uint8: `OrderKind::Mine` 0, `OrderKind::Dock` 1) and the rock id (uint32, 0 for a dock order). It is in `GameCommon/FlightProtocol.h` beside the other messages, with its own `RequestedOrder` rather than `GameLogic`'s `Order`, which the client must not see. `Decode` is strict: a short or long message, an order kind out of range and a dock order that names a rock are refused.

**`FLIGHT_PROTOCOL_VERSION` stays 1**, as it did through steps 1 to 3: this MVP is unreleased, so no build speaking version 1 without `OrderRequest` was ever out.

**The client sends, the server decides.** `FlightClient::SendOrder` sends one as it is; the client predicts nothing, since a Miner is a ship it watches, not one it flies. `FlightServer::ReadCommands` reads it with the connection's commands at the start of a tick and hands it to ADR-024's `OrderMiner(playerId, shipId, order)`, which takes it only for a connected player's own Miner in the sector and, for a `MineOrder`, a rock in the belt. **An order it refuses is dropped and counted** (`DroppedOrders()`), never answered and never trusted: another player's Miner, the player's own Frigate, a ship not in the sector, a rock that is gone, and ship 0 each have a case in `AnOrderRequestThePlayerMayNotGiveIsDroppedAndCounted`. **An `OrderRequest` that does not decode closes the connection**, as any malformed message does.

**When it takes effect.** The frame loop sends a frame's orders before that frame's tick commands, so the server applies an order on the first tick that reads it: with no delay, the next tick (`AnOrderRequestTakesEffectOnTheNextTick`). With F8's delay on, it waits as a command does.

### The Debug test key is gone

ADR-024's `#if defined(_DEBUG)` block in `Main.cpp`, which ordered both Miners to the nearest rock while M was held, is deleted. Nothing else used M. `NearestRock`, `MinerShips` and `OrderMiner` stay: `--measure mining` and the server use them.

## Measurements

**The pick masks' memory**: 14,383 bytes of bits for the five sprites that have one, plus a few bytes a cell and a frame of bookkeeping. Measured by baking the five sprites with `Tools/BakeSprites.py` from the art at this commit and running `SpritePickMask::Build` over each baked `.dds` and `.json` with the repository's own code (a throwaway `main` outside the repository), reading `MaskBytes()`:

| Sprite | Frames | `MaskBytes()` |
|---|---:|---:|
| `Spaceship-Miner` | 208 | 10,399 |
| `Orbital-Starbase` | 1 | 3,336 |
| `Asteroid-Large` | 1 | 432 |
| `Asteroid-Medium` | 1 | 165 |
| `Asteroid-Small` | 1 | 51 |
| **Total** | | **14,383** |

The Miner's 208 frames share 141 cells after the bake's deduplication, and the mask shares them in the same way.

**A pick** walks the frame's drawn sprites from the front, and for each of a kind it looks for, tests one rectangle and at most one bit. It was not timed: it runs once a click, not once a frame.

## What this forecloses

- **A click picks what the last frame drew.** Anything pickable has to be in the drawn list with its mask; a pickable thing drawn some other way is not pickable.
- **The pick shape is the sprite's drawn pixels (alpha above zero), at the art's resolution.** A faint translucent glow round a sprite is clickable. A larger hit area for a small or fast ship would be a second shape, not a change to this one.
- **The HUD answers first.** Anything step 5 draws that takes a click is asked before the world, in `HudClaimsClick`.
- **Orders are requests the server may drop without a reply.** A client that wants to know an order was refused has to see it in the next snapshot (its Miner's phase does not change).

## Left open

- **No drag-box selection and no double-click.** §5 asks for neither.
- **`DroppedOrders` is counted, not reported.** It is in no log and no `--measure` column yet.
- **An order is not echoed.** The marker shows the click, not the server's acceptance; a refused order still shows its marker.
- **`MineOrder` on a rock another player's Miners are cutting** is accepted, as ADR-024 left it; whether Miners should share a rock is for the owner.

## Verification

All on Linux:

- The repository's portable code and every test suite, built with g++ and with clang++: `454 tests, 0 failed` each. The same with g++ under AddressSanitizer and UndefinedBehaviorSanitizer: `454 tests, 0 failed`, with no sanitizer report.
- clang-tidy over every added or changed `.cpp` that builds on Linux; `Build/CheckFormat.py` and `Build/CheckProjectFiles.py` clean; `Tools/BakeSprites.py --check` clean.
- `FlightScene.cpp`, `Main.cpp`, `Window.cpp` and `SpriteAsset.cpp`, which are Windows-only, compiled syntax-only with MinGW.
- `Tools/ArtGen/Selection.lua` run under a stand-in for Aseprite's scripting API (Lua 5.4, outside the repository): the file written from what it drew is byte for byte the committed `UI-Selection.aseprite`. It was not run in Aseprite itself, which is not installed here.

**Not built with MSVC, not run, and not looked at.** Clicking, the bracket, the marker and the eaten activation click are for the owner to check on Windows (`MVP-Mining.md` §8).
