-- Habitat, for RenderModels.lua. Ship models are in ship coordinates (f forward, r right, z up); station models in world
-- coordinates from the footprint's top corner. Units are world units, 16 to a tile.
local S = ...
local rb, slots = S.rb, S.slots
local model = {
  mode = "station", a = 2, b = 2, up = 20, frames = 1, duration = 0.1,
  -- Where damage strikes, in order (Design/StationStates.md): the block's two front faces, its roof, the upper block and the back of the roof.
  breaches = {{28, 17, 5}, {16, 27, 5}, {14, 23, 10}, {20, 15, 12}, {25, 10, 10}},
  parts = function()
    return {
      {"box", 4, 28, 6, 27, 0, 10, "station"},
      {"box", 28, 28.6, 9, 13, 3, 7, "amber"},
      {"box", 28, 28.6, 15, 19, 3, 7, "amber"},
      {"box", 28, 28.6, 21, 25, 3, 7, "amber"},
      {"box", 7, 25, 27, 27.6, 4, 6, "amber"},
      {"box", 8, 20, 9, 20, 10, 15, "station"},
      {"box", 12, 17, 12, 17, 15, 16, "teal"},
      {"box", 22, 26, 9, 13, 10, 12.5, "station"},
      {"box", 22, 26, 20, 24, 10, 11.5, "station"},
    }
  end,
}
return model
