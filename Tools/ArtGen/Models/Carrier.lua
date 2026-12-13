-- Carrier, for RenderModels.lua. Ship models are in ship coordinates (f forward, r right, z up); station models in world
-- coordinates from the footprint's top corner. Units are world units, 16 to a tile.
local S = ...
local rb, slots = S.rb, S.slots
local model = {
  canvas = {120, 100}, origin = {60, 54},
  engine = {-30, 0, 3.5}, gun = {27.5, 0, 3.5}, pivot = {0, 0, 4}, glowWidth = 3, glowOffsets = {0}, glowLen = 1.2,
  parts = (function()
    local t = {
      rb(9, 27.5, 6.5, 0, 7, 2, "hull", {stripeTop = true}),
      rb(-9, 9.5, 6.5, 0, 7, 2, "hull", {stripeTop = true}),
      rb(-27.5, -8.5, 6.5, 0, 7, 2, "hull"),
      rb(-23, -10, 4.5, 6.5, 11, 2, "hull"),
      {"sphere", -25, 0, 11, 4, "hull"},
      {"cylf", -30, -27, 0, 3.5, 3, "dark"},
      {"box", -10.4, -9.8, -3, 3, 8, 9.5, "window"},
    }
    slots(t, {11, 15, 19, 23}, 2.2, 1.8, 5.2, 6.5, "dark")
    return t
  end)(),
}
return model
