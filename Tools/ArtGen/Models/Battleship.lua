-- Battleship, for RenderModels.lua. Ship models are in ship coordinates (f forward, r right, z up); station models in world
-- coordinates from the footprint's top corner. Units are world units, 16 to a tile.
local S = ...
local rb, slots = S.rb, S.slots
local model = {
  canvas = {136, 112}, origin = {68, 60},
  engine = {-36.5, 0, 5}, gun = {34.5, 0, 5}, pivot = {0, 0, 5}, glowWidth = 3, glowOffsets = {0}, glowLen = 1.3,
  parts = (function()
    local t = {
      rb(18, 34.5, 6, 1, 9, 2.5, "hull", {stripeTop = true}),
      rb(-8, 18.5, 7.5, 0, 10, 2.5, "hull", {stripeTop = true}),
      rb(-31, -7.5, 7.5, 0, 10, 2.5, "hull"),
      rb(-26, 26, 5, -2, 1, 1.5, "hull"),
      rb(-23, -9, 5, 9.5, 14, 2, "hull"),
      {"sphere", -28, 0, 12.5, 5, "hull"},
      {"cylf", -36.5, -30, 0, 5, 4, "dark"},
      {"box", 34.2, 34.8, -2.5, 2.5, 3, 6, "dark"},
      {"box", -9.4, -8.8, -3.5, 3.5, 11, 12.5, "window"},
    }
    slots(t, {-2, 3, 8, 13}, 2.5, 3.5, 6, 7.5, "dark")
    return t
  end)(),
}
return model
