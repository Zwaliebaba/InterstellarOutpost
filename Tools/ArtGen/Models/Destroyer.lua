-- Destroyer, for RenderModels.lua. Ship models are in ship coordinates (f forward, r right, z up); station models in world
-- coordinates from the footprint's top corner. Units are world units, 16 to a tile.
local S = ...
local rb, slots = S.rb, S.slots
local model = {
  canvas = {88, 76}, origin = {44, 42},
  engine = {-19.5, 0, 3.5}, gun = {17.5, 0, 3.5}, pivot = {0, 0, 4}, glowWidth = 2, glowOffsets = {0},
  parts = (function()
    local t = {
      rb(5, 17.5, 5, 0, 7, 1.8, "hull"),
      rb(-6, 5.5, 5, 0, 7.5, 1.8, "hull", {stripeTop = true}),
      rb(-4, 3, 3.5, 7, 10, 1.5, "hull"),
      rb(-15.5, -5.5, 5, 0, 7, 1.8, "hull"),
      {"sphere", -11, 0, 9, 3.6, "hull"},
      {"cylf", -19.5, -15.5, 0, 3.5, 2.5, "dark"},
    }
    slots(t, {8, 11.5, 15}, 2, 2, 5, 5, "dark")
    return t
  end)(),
}
return model
