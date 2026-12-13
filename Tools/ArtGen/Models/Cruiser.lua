-- Cruiser, for RenderModels.lua. Ship models are in ship coordinates (f forward, r right, z up); station models in world
-- coordinates from the footprint's top corner. Units are world units, 16 to a tile.
local S = ...
local rb, slots = S.rb, S.slots
local model = {
  canvas = {104, 88}, origin = {52, 48},
  engine = {-23, 0, 4}, gun = {21, 0, 3.8}, pivot = {0, 0, 4}, glowWidth = 2, glowOffsets = {0}, glowLen = 1.1,
  parts = {
    rb(4, 21, 4.5, 0.5, 7, 2.5, "hull", {stripeTop = true}),
    rb(-12, 4.5, 5.5, 0, 8, 2.5, "hull", {stripeTop = true}),
    rb(-19.5, -11.5, 5.5, 0, 8, 2.5, "hull"),
    {"sphere", -15.5, 0, 9.5, 4, "hull"},
    {"cylf", -23, -19, 0, 4, 2.6, "dark"},
    {"box", 2, 3, -5.8, -5.2, 2.5, 4.5, "dark"}, {"box", 2, 3, 5.2, 5.8, 2.5, 4.5, "dark"},
  },
}
return model
