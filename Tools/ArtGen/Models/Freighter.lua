-- Freighter, for RenderModels.lua. Ship models are in ship coordinates (f forward, r right, z up); station models in world
-- coordinates from the footprint's top corner. Units are world units, 16 to a tile.
local S = ...
local rb, slots = S.rb, S.slots
local model = {
  canvas = {112, 88}, origin = {56, 50},
  engine = {-29, 0, 4.5}, gun = {29, 0, 3.5}, pivot = {0, 0, 4}, glowWidth = 2, glowOffsets = {-2.5, 2.5},
  parts = {
    {"box", -27, -14, -5, 5, 0, 9, "hull"},                                   -- the tug
    {"box", -25, -17, -4, 4, 9, 13, "hull", stripeTop = true},                 -- its bridge
    {"box", -17.4, -16.6, -3, 3, 10, 12, "window"},
    {"cylf", -29, -27, -2.5, 4.5, 2, "dark"},                                  -- two engines
    {"cylf", -29, -27, 2.5, 4.5, 2, "dark"},
    {"box", -14, 20, -1.5, 1.5, 0.5, 2.5, "hull"},                             -- spine
    {"box", -13, -3, -4.5, 4.5, 0, 8, "blue", cargo = true},
    {"box", -2, 8, -4.5, 4.5, 0, 8, "green", cargo = true},
    {"box", 9, 19, -4.5, 4.5, 0, 8, "red", cargo = true},
    {"box", -14, 20, -5.2, -4.2, 7.5, 9, "hull", stripeTop = true},            -- the cargo frame's rails
    {"box", -14, 20, 4.2, 5.2, 7.5, 9, "hull", stripeTop = true},
    {"box", 20, 26, -4.5, 4.5, 0, 7.5, "hull"},                                -- bow
    {"box", 26, 28.5, -2.5, 2.5, 1, 5.5, "hull"},
    {"box", 25, 25.6, -3, 3, 4.5, 6.5, "window"},
  },
}
model.scale, model.glowLen = 0.72, 0.9  -- the size ladder: 1.5x the Frigate
return model
