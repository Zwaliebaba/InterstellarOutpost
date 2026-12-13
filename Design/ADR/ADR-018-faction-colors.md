# ADR-018 — Faction colours: a ramp swap in the sprite pixel shader

**Status:** accepted, 2026-12-13. Step 5 of MVP 3 ([`MVP-Network.md`](../MVP-Network.md) §5). Builds the owner's "recoloured at runtime" decision of 2026-12-12 (`Design.md`, *Team colour*) on [ADR-001](ADR-001-sprite-textures.md)'s textures and [ADR-002](ADR-002-sprite-renderer.md)'s renderer. **Not verified on screen:** this was written on Linux, where Direct3D 12 cannot run. It compiles (shaders with `dxc`, C++ with MinGW's syntax check and natively for the portable parts) and the pure parts are unit-tested, but nobody has seen a recoloured ship drawn.

## Context

`Design.md` has eight faction colours, each a four-step ramp replacing the hull's four grey steps `#394a50` `#819796` `#a8b5b2` `#c7cfcc`, and says each sprite is drawn once and recoloured by the game. MVP 3 draws the player Navy and the drones Red. R9 asks that the engine know nothing of factions.

## Decision

- **Where the swap happens: the sprite pixel shader**, per instance. A `SpriteInstance` gains `std::uint8_t rampIndex`; 0 draws the sprite as baked, N draws it with replacement ramp N. The vertex shader reads it from the instance (`rampWord & 0xFF`; the three padding bytes after it are never read) and hands it to the pixel shader as a non-interpolated value. No second texture, no variant sheets and no extra draw call.
- **The engine side is `Neuron::ColorRamp`** (four `0x00RRGGBB` steps, darkest first) and `SpriteRenderer::SetColorRamps(source, replacements)`. It keeps at most `MAX_REPLACEMENT_RAMPS` = 8 replacements and may be called at any time; the next frame uses it. `Draw` sets a `rampIndex` that names no replacement to 0 (as baked) rather than reading beyond the table.
- **The match is exact, and the same in C++ and HLSL.** ADR-001 bakes uncompressed `B8G8R8A8_UNORM` with a locked palette, and sprites are read with `Load` (ADR-002), so a texel is the baked 8-bit colour and nothing between. The tolerance is half an 8-bit step per channel; two distinct 8-bit colours are a whole step apart, so only an identical colour matches. `Neuron::MatchRampStep` compares integers. The shader recovers the integer with `uint3(texel.rgb * 255.0f + 0.5f)`: a texel `n` arrives as `n / 255`, and `floor(n / 255 * 255 + 0.5)` is `n` because the float error is far below 0.5. The unit test `TheShaderRecoversTheSameEightBitValueFromEveryUnormTexel` runs that expression in 32-bit float for all 256 values on the CPU. The GPU's own unorm conversion is the one thing not exercised.
- **Constants.** A root constant buffer view at `b1`, visible to the pixel shader, is the fourth root parameter (the root constants at `b0`, the instance SRV and the texture table are unchanged). It holds `uint4 g_sourceRamp` then `uint4 g_replacementRamps[8]`: 144 bytes, in a 256-byte upload buffer per frame in flight, persistently mapped and rewritten each frame from a copy the renderer keeps, so a change never races a frame the GPU is still reading. Replacement N − 1 is `rampIndex` N. Barriers and descriptions are hand-written; no `d3dx12.h`.
- **The game's table** (`GameApp/FactionColors.h`) is the eight ramps in `Design.md`'s order, `FactionRamp::Gray` first. The enumerator is spelled `Gray` (R11); the design prose says Grey. Index N of `FACTION_RAMPS` is what `rampIndex` N draws, so Gray, the hull as drawn, is index 0 and means no swap; `ReplacementRamps()` is entries 1 to 7. `PLAYER_FACTION` draws Navy (1), `ENEMY_FACTION` Red (5), and a faction the table does not know draws as drawn.
- **What is recoloured.** Every ship, by its faction in the snapshot (the own ship's from its own `SensedShip`; `SnapshotTimeline::FactionOf` was added so an event for another ship, which the timeline may no longer hold drawn, can still say whose debris it leaves). A destroyed ship's debris, in its faction's ramp.
- **What is not:** the damage overlay, whose smoke greys include hull steps and would be tinted (effect overlays are drawn without a ramp swap, `rampIndex` 0), the explosion, the shield, the arrival flash, the laser's shots, hits and muzzle flash, and the stations. The outline `#151d28`, the orange stripe `#e8c170` `#de9e41` `#be772b` and the blue engine glow are not on a hull step and stay, as `Design.md` says.

## Finding: the debris and damage art do not sit wholly on the hull steps

`MVP-Network.md` §5 assumed the debris is drawn from the hull's own steps. Reading the art (`Art/Effects/Effect-Debris.aseprite` and `Effect-Damage.aseprite`, every frame rendered, opaque pixels other than the `#090a14` background counted, with the scratch tool `asedump.py`):

- **Debris:** 3,689 pixels. 1,948 (53%) are the hull steps `#394a50` (823), `#819796` (530) and `#a8b5b2` (595); none is `#c7cfcc`. 1,267 (34%) are the *old* greys `#202e37` (772) and `#577277` (495), which the hull moved off in the 2026-12-12 recolour (`Design.md`, *Ship colours*) and the debris was not moved with it. The rest is the stripe and fire colours.
- **Damage:** 953 pixels. 242 (25%) are hull steps (`#394a50` 216, `#819796` 26); the rest is the old `#202e37` and `#577277`, the outline, fire and smoke.

So debris and damage are recoloured only where they use hull steps, and a recoloured wreck is part Navy or Red and part old grey. Both are drawn with the faction's `rampIndex` anyway, which is harmless to the parts that are not on a hull step. The fix is in the art, not the shader: move those two files' greys up the ramp like the ship sheets. That is the owner's to ask for and was not done here.

*2026-12-13: the owner asked for it, and `Effect-Debris.aseprite` was moved with the ships' mapping (`#202e37`→`#394a50`, `#394a50`→`#819796`, `#577277`→`#a8b5b2`, `#819796` and `#a8b5b2`→`#c7cfcc`). Counted over every frame's opaque pixels with the scratch reader, the `#090a14` background excluded: 3,689 before and after. The grey pixels were 3,215 on five steps (`#394a50` 823, `#202e37` 772, `#a8b5b2` 595, `#819796` 530, `#577277` 495) and are 3,215 after, all on the four hull steps (`#394a50` 772, `#819796` 823, `#a8b5b2` 495, `#c7cfcc` 1,125). The stripe and fire colours (474) are unchanged, and layers, tags and frame durations were compared before and after. `Effect-Damage.aseprite` was **not** changed: looking at its frames, every grey in it (`#202e37` 230, `#394a50` 216, `#577277` 39, `#819796` 26) is smoke (puffs in `Light_Loop`, a dithered column in `Heavy_Loop`), and `#ebede9` (71) is the fire's white core, so none of it is hull. It is still drawn with the faction's `rampIndex`, which tints its `#394a50` and `#819796` smoke pixels; leaving the damage overlay off the ramp is a code change and was not made here (made later the same day: the overlay is drawn with `rampIndex` 0). The change and the owner's other decisions of the day are in `Design.md` §1 (Wreck art).*

## What this forecloses

- **Per-pixel recolour regions beyond four steps.** A sprite recolours exactly the four source colours; a fifth recoloured colour needs a wider ramp and a new decision.
- **A source colour used for something else.** The hull's four greys mean "faction" in every sprite drawn with a `rampIndex`; art that wants one of them as plain grey must not be drawn with a ramp.
- **More than 8 replacement ramps** without growing the constant buffer.
- **Translucent recolour.** Alpha passes through unchanged and is 0 or 1 by ADR-001. *2026-12-13, ADR-025: alpha can now be anything; it still passes through, and a translucent pixel recolours when its colour is exactly a hull step. The four steps are reserved for hulls.*

## Left open

- **It has not been seen.** The first run on Windows checks that Navy and Red ships read as such, that the stripe and glow survive, and that a `rampIndex` of 0 draws exactly as before. Anything that looks wrong there is a defect in this ADR's claims, not a change to them.
- **Stations' owners,** which would give them a ramp, and the **class icons** that `Design.md` draws in the faction's colour at small sizes; neither is drawn yet.
- **Cost.** The ramp compare runs for every texel of a sprite with a `rampIndex` other than 0 and none for the rest. Not profiled.
