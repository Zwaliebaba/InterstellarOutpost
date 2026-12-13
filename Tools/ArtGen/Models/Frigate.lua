-- Frigate, for RenderModels.lua. Ship models are in ship coordinates (f forward, r right, z up); station models in world
-- coordinates from the footprint's top corner. Units are world units, 16 to a tile.
local S = ...
local rb, slots = S.rb, S.slots

-- The size ladder's reference, 1x: as long as the hand-drawn Frigate (39 px at D3), which the game's collision square
-- and effects are measured from (ADR-015). A slim two-part nose boom on a wider, taller engine block with a raised cap.
local model = {
  canvas = {80, 72}, origin = {40, 40},
  engine = {-15.5, 0, 4}, gun = {13.8, 0, 3}, pivot = {0, 0, 4}, glowWidth = 5, glowCone = true, glowOffsets = {0}, stripeHalf = 0.75,
  parts = (function()
    local t = {
      rb(4, 13.8, 3.4, 0.5, 5.5, 1.5, "hull", {stripeTop = true}),
      rb(-3, 4.5, 3.7, 0.3, 5.8, 1.5, "hull", {stripeTop = true}),
      rb(-13.5, -2.5, 5.6, 0, 8, 2.2, "hull", {stripeTop = true}),
      rb(-12, -4.5, 4.2, 7.5, 9.6, 1.6, "hull"),
      {"cylf", -15.5, -13.5, 0, 4, 2.6, "dark"},
      {"box", 13.5, 14, -1.8, 1.8, 1.6, 3.8, "dark"},
      {"box", 5.5, 12, 3.1, 3.6, 1.6, 2.6, "dark"}, {"box", 5.5, 12, -3.6, -3.1, 1.6, 2.6, "dark"},
    }
    slots(t, {-11, -8.7, -6.4}, 1.4, 1.6, 3.4, 5.6, "dark")
    return t
  end)(),
}
return model
