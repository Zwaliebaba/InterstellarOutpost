-- ElectronicWarfare, for RenderModels.lua. Ship models are in ship coordinates (f forward, r right, z up); station models in world
-- coordinates from the footprint's top corner. Units are world units, 16 to a tile.
local S = ...
local rb, slots = S.rb, S.slots

-- 1 1/4x on the size ladder (49 px at D3). A long, low, narrow hull carrying a raised nose block, two humps along the
-- spine and a dome over the engine: the sensor ship.
local model = {
  canvas = {96, 80}, origin = {48, 44},
  engine = {-17.3, 0, 3}, gun = {17.3, 0, 3}, pivot = {0, 0, 3.5}, glowWidth = 4, glowCone = true, glowOffsets = {0}, stripeHalf = 0.75,
  parts = {
    rb(-15.5, 17.3, 3.6, 0, 4, 1.5, "hull", {stripeTop = true}),
    rb(11, 17.3, 3.6, 0, 7, 2.6, "hull"),
    rb(1, 9.5, 3.2, 3, 7.5, 2.2, "hull", {stripeTop = true}),
    rb(-7, 0.5, 3.2, 3, 7.5, 2.2, "hull", {stripeTop = true}),
    rb(-15.5, -8, 3.6, 0, 5, 1.5, "hull"),
    {"sphere", -11.5, 0, 6, 3.6, "hull"},
    {"cylf", -17.3, -15.5, 0, 3, 2.2, "dark"},
  },
}
return model
