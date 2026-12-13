-- Probe, for RenderModels.lua. Ship models are in ship coordinates (f forward, r right, z up); station models in world
-- coordinates from the footprint's top corner. Units are world units, 16 to a tile.
local S = ...
local rb, slots = S.rb, S.slots
local model = {
  canvas = {80, 80}, origin = {40, 46},
  engine = {-7.5, 0, 9}, gun = {11, 0, 9}, pivot = {0, 0, 9}, glowWidth = 2, glowOffsets = {0},
  parts = {
    {"box", -5, 5, -5, 5, 4, 14, "hull", stripeTop = true},                    -- the bus
    {"box", -3, 3, -5.7, -5, 6, 12, "panel"},
    {"box", -3, 3, 5, 5.7, 6, 12, "panel"},
    {"cylf", -7.5, -5, 0, 9, 2, "dark"},                                        -- engine
    {"dish", {5.5, 0, 9}, {1, 0, 0}, 9.5, 3, "dish"},                                         -- the dish, facing forward
    {"rod", 5, 0, 9, 11.5, 0, 9, 0.7, "dark"},                                   -- feed horn
    {"rod", -2, -3, 4, -8, -9, -8, 0.7, "dark"},                                 -- three legs
    {"rod", -2, 3, 4, -8, 9, -8, 0.7, "dark"},
    {"rod", 3, 0, 4, 9, 0, -8, 0.7, "dark"},
    {"rod", -3, 3, 14, -9, 6, 21, 0.6, "green"},                                 -- boom
    {"sphere", -10, 6.5, 22.5, 3, "green"},
  },
}
return model
