-- Miner, for RenderModels.lua. Ship models are in ship coordinates (f forward, r right, z up); station models in world
-- coordinates from the footprint's top corner. Units are world units, 16 to a tile.
local S = ...
local rb, slots = S.rb, S.slots
local model = {
  canvas = {96, 80}, origin = {48, 44},
  engine = {-15, 0, 3.5}, gun = {25, -3, 3}, pivot = {0, 0, 4}, glowWidth = 2, glowOffsets = {-2, 2},
  parts = {
    {"box", -13, 4, -4.5, 4.5, 0, 7, "hull", stripeTop = true},                -- hull
    {"box", 0, 8, -3.5, 3.5, 0, 6, "hull"},                                     -- nose block
    {"box", -6, 3, -3, 3, 7, 10, "hull"},                                       -- cab
    {"box", 2.9, 3.5, -2.2, 2.2, 7.8, 9.2, "window"},
    {"box", -11, -3, 4.5, 8.5, 0.5, 5.5, "hull"},                               -- ore hopper
    {"box", -10, -4, 5, 8, 5.5, 6.2, "stripe"},
    {"cylf", -15, -13, -2, 3.5, 1.8, "dark"},                                   -- engines
    {"cylf", -15, -13, 2, 3.5, 1.8, "dark"},
    {"rod", 6, -2.5, 4, 13, -4.5, 6.5, 1.5, "hull"},                              -- the mining arm
    {"rod", 13, -4.5, 6.5, 21, -3.5, 3.5, 1.3, "hull"},
    {"sphere", 13, -4.5, 6.5, 2.2, "stripe"},
    {"sphere", 6, -2.5, 4, 2.2, "stripe"},
    {"rod", 21, -3.5, 3.5, 24.5, -3, 3, 1.8, "dark"},                           -- cutter head
    {"sphere", 21, -3.5, 3.5, 2, "stripe"},
  },
}
model.scale, model.glowLen = 0.67, 0.8  -- the size ladder: 1x the Frigate
return model
