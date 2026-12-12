# ADR-014 — Combat effects

**Status:** accepted, 2026-12-12. Step 5 of MVP 2 ([`MVP-Combat.md`](../MVP-Combat.md) §1 and §3). Draws what ADR-012's events and percentages say, on ADR-013's two timelines. Nothing in the protocol changes.

## Context

MVP-Combat §1 names the art: two damage stages from `Effect-Damage`, a shield hit from `Effect-Shield-Small`, destruction as `Effect-Explosion-Small` followed by one of `Effect-Debris`'s drifts, and arrival as `Effect-FTL-Small`'s `JumpIn`. Until this step every hit on a ship showed the laser's `Hit`. The art leaves three things open: where each effect is anchored, how the debris follows the explosion, and on which timeline the own ship's effects play.

## Decision

- **Every effect is drawn round the middle of its canvas.** None of the five sheets has slices. Measured in the baked sidecars, each tag's content sits roughly centred on its canvas: the damage plume spans x 12–21 of 32; the shield x 3–51 of 56; the explosion x 2–45 of 48; the arrival x 1–62 of 64. The laser has always been drawn this way. A sheet that needs another anchor gets a slice, and this rule gives way to it.
- **Damage stages** are derived from `hullPercent`, as ADR-012 has it (`DamageStageFor`): `Light_Loop` at or below `DAMAGE_LIGHT_PERCENT`, `Heavy_Loop` at or below `DAMAGE_HEAVY_PERCENT`. The loop is drawn over the hull, centred on the ship's `Pivot`, on the render clock. Another ship's percentage comes from the delayed timeline, with its earlier snapshot. The own ship's comes from the newest snapshot.
- **A shield hit** plays `Hit` once over the ship it struck and follows that ship as it is drawn. If the ship is not drawn, nothing plays. **A hull hit** plays the laser's `Hit` where the shot stopped. **A ram** shows on each ship what it did to it: a shield, or a hull hit at the point where they met, shown once when both hulls were struck.
- **Destruction** plays `Explode` where the ship was destroyed. When it finishes, the ship's debris drift plays from there: `Drift_A`, `B` or `C`, chosen by the ship's id, so every client shows the same one. Both carry on at the velocity `ShipDestroyed` reports, the ship's when it died (`DriftPositionWorld`). Another ship disappears when the delayed clock reaches its destruction, even if the snapshot the clock is between still holds it.
- **Arrival** plays `JumpIn` where the ship arrived, as it appears.
- **The own ship's destruction and arrival play when the snapshot arrives,** not on the delayed clock. The own ship is drawn in the present (ADR-013). On the delayed clock it would vanish, or appear, six ticks before its effect. Shield and hull hits on the own ship stay on the delayed clock with everyone else's shots, since the shot that struck is drawn there.
- **Every effect is small.** MVP-Combat §0 made the Destroyer the drones' stand-in because it was the Frigate's size. Since master's `65ed58f` it is drawn larger, at 88 × 76 against the Frigate's 64 × 64. Its collision square and its effects are still the Frigate's, as §0 decided; changing either is the owner's call.

## What this forecloses

- Effects are client-only, derived from the snapshot. None is sent, and none changes what the server decides.
- Debris drifts in a straight line at the ship's last velocity and stops when its animation ends. It does not collide and is not an entity. Wrecks that stay, or that can be salvaged, would be a new decision.
- An effect that follows a ship (the shield) is tied to the ship as it is drawn. One that must keep playing after the ship has gone has to be a point effect.
