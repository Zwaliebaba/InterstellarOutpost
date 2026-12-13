-- Tanker, for RenderModels.lua. Ship models are in ship coordinates (f forward, r right, z up); station models in world
-- coordinates from the footprint's top corner. Units are world units, 16 to a tile.
local S = ...
local rb, slots = S.rb, S.slots
local model = {
  canvas = {104, 88}, origin = {52, 48},
  engine = {-23, 0, 4}, gun = {21, 0, 4}, pivot = {0, 0, 4}, glowWidth = 2, glowOffsets = {0}, glowLen = 1.1,
  parts = {
    rb(7, 21, 5.5, 0, 8, 3, "hull", {stripeTop = true}),
    rb(-7, 7.5, 5.5, 0, 8, 3, "hull", {stripeTop = true}),
    rb(-20, -6.5, 5.5, 0, 8, 3, "hull"),
    rb(-17, -8, 4, 7.5, 10.5, 2, "hull"),
    {"box", -8.4, -7.8, -2.5, 2.5, 8.5, 10, "window"},
    {"cylf", -23, -20, 0, 4, 3, "dark"},
  },
}
return model
