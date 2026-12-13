-- Fighter, for RenderModels.lua. Ship models are in ship coordinates (f forward, r right, z up); station models in world
-- coordinates from the footprint's top corner. Units are world units, 16 to a tile.
local S = ...
local rb, slots = S.rb, S.slots
local model = {
  canvas = {40, 36}, origin = {20, 20},
  engine = {-7.5, 0, 1.4}, gun = {7, 0, 1.3}, pivot = {0, 0, 1.4}, glowWidth = 1, glowOffsets = {0}, glowLen = 0.4,
  parts = {
    rb(-5.5, 5.5, 1.7, 0, 2.8, 0.8, "hull"),
    {"box", -4, 0.5, -4.8, 4.8, 0.6, 1.7, "hull"},
    rb(4.5, 7, 1.1, 0.4, 2.2, 0.5, "nose"),
    {"box", 1, 3, -0.8, 0.8, 2.6, 3.2, "window"},
    {"cylf", -7.5, -5.5, 0, 1.4, 1.1, "dark"},
  },
}
return model
