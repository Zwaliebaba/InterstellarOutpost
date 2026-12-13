# ADR-034 — A building's eight states are tags in its own sprite, generated from its 3D model, and the bake check holds them all or none

**Status:** accepted, 2026-12-13, on the owner's request that day ("for every building, we need to add the following states: dark (off), regular (on), 5 stages of damaged and destroyed") and the owner's answers recorded in [`StationStates.md`](../StationStates.md) §0. Builds that file's §3 (the sprite format) and §4 (how the art is made), and the drawing half of its §5. The server's state and the wire are not part of it.

## Context

The tutorial ([`Story.md`](../Story.md) §3) opens on a claim whose buildings are dark, and stations will be damaged by players and aliens (`StationStates.md` §0, 9). Every building therefore needs to look switched off, working, damaged in five stages and destroyed. Before this change a building was one animation: 28 sprites under `Art/Orbitals` and `Art/Structures`, 8 of them 3D models in `Tools/ArtGen` (the Starbase among them), 2 drawn by 2D scripts (the MiningRig and the Solarfield) and 18 drawn by the owner, some reworked by conversion scripts.

The owner chose that all 18 hand-drawn buildings become 3D models (§0, 3), so every state is rendered rather than drawn.

## Decision

**1. The format.** One sprite per building, as before. The states are **tags**: `On` (the building's own animation, looping), `Dark`, `Damaged1` to `Damaged5`, `Destroyed`, and optionally `PowerUp`, which plays once. A building with states carries five 1 × 1 slices, `Breach_1` to `Breach_5`, in the order damage spreads; the game anchors the shared damage overlays there. The `Footprint_<a>x<b>` slice is the same in every state. Fire, smoke and sparks never appear in a building's own frames: they come from `Effect-StationDamage`, or from `Effect-StationDamage-Small` on a 1 × 1 building. Each overlay carries a `Breach` slice for its own anchor.

**2. The check.** `Tools/BakeSprites.py --check` treats a sprite in `Orbitals/` or `Structures/` as a building with states as soon as one of its tags is a state's name. From then on it requires all eight state tags, no other tag, none repeated, and `Breach_1` to `Breach_5` as 1 × 1 slices with a single key each. A building with no state tags passes as an On-only sprite, which the game draws with its whole sheet (the fallback of `StationStates.md` §3). The trigger is a state's name, not "any tag", because five of the owner's drawings had animation tags of their own (`artgrav`, `siege`, `power up` and others). All 28 buildings carry the states now, so the fallback has no user today.

**3. The art is generated.** All 28 buildings are models in `Tools/ArtGen/Models/`, rendered by `RenderModels.lua` in the `stations` and `starbase` recipes of `Generate.py`. A model gives five `breaches`, and the renderer works out every other state from the same parts: lights to their unlit colours in `Dark`; for damage, scorch, holes with girders behind them and torn-away chunks round the breaches, growing at each stage; lights going out by a seeded hash; fragile parts breaking off; and the deepest wounds in `Destroyed`. Every state but `On` shows the model's first frame. `Deck.lua` gives a decked building an unlit deck and a torn one. The settings a model can use are listed in `Tools/ArtGen/README.md`, and what each state looks like is described in `StationStates.md` §9. Two conversion recipes are retired, `decks` and `orbitals`, together with `Accents.lua` and `Orbitals.lua`, because their inputs are now models. So are the MiningRig's and the Solarfield's 2D scripts. The MiningRig's asteroid is still painted by `Rock.lua`, as the model's backdrop. All new colours come from the VGA palette already in use (ADR-027).

**4. The client draws the state it holds.** `GameCommon/StationState.h` defines `StationStage` (Intact, Damaged1 to Damaged5, Destroyed), `StationState` (a stage and a power bit), `StationStageFor` (integrity in fifths), `StationStateTag`, `BreachOverlays` (which overlay each breach shows at each stage, per `StationStates.md` §1) and `WRECK_SMOULDER_MS` (60 000). `FlightScene::SetStationState` plays the change-of-state effects: `Effect-Explosion-Small` at the newest breach for a worse stage, `Effect-Explosion-Large` on destruction, and `PowerUp` when power comes on. Every station starts On and intact. A Debug build steps every station through the states with F10, so they can be looked at.

## Measured

- **Texture.** The 28 buildings bake to **5.60 MiB** of DDS, up from **3.77 MiB** at `6a3e4e9f` (the commit before the states), so **+1.83 MiB**; `StationStates.md` §3 estimated 2.3 MB. All the DDS together went from 55.8 to 57.6 MiB. Measured by baking `git archive 6a3e4e9f Art` and the new `Art/` with `BakeSprites.py`, and summing the `.dds` files in `Orbitals/` and `Structures/` other than the wreck and scaffold decks.
- **The biggest sheet** is the Starbase's: **435 × 662** for 39 frames in 30 cells, well inside the 16384 texture limit. The PowerStation's is 319 × 619. Both figures come from `BakeSprites.py --check`.
- **Time.** `Generate.py stations starbase` took **30 min 15 s** on the owner's machine. The Starbase alone takes about 9 minutes; the 27 others take from 6 seconds to a few minutes each.

## What it forecloses

- **A new building is not finished until it renders all eight states**, which in practice means it is a model with five breaches. A hand-drawn building would need eight drawings, or would fall back to its whole sheet.
- **Fire and smoke belong to no one building.** A building whose damage should look special needs an overlay of its own.
- **A building's footprint is fixed across its states**, so a hulk blocks as the building did.
- **The owner's hand-drawn buildings are replaced** by models made after them. The drawings live on in git history: the last revision that has them is `6a3e4e9f`.
- **Dark and damaged together is not drawn.** The `Damaged<n>_Dark` tags wait until station damage is built (`StationStates.md` §0, 4). Adding them would extend the check's list of state tags.
