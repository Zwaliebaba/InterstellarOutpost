-- Module, for RenderModels.lua. Ship models are in ship coordinates (f forward, r right, z up); station models in world
-- coordinates from the footprint's top corner. Units are world units, 16 to a tile.
local S = ...
local rb, slots = S.rb, S.slots
local model = {
  mode = "station", a = 1, b = 1, up = 22, frames = 1, duration = 0.1,
  -- Where damage strikes, in order (Design/StationStates.md): the two front faces, the top block's roof, the roof and the top block's side.
  breaches = {{13.5, 8, 3}, {8, 13.5, 3}, {8, 8, 9}, {11, 11, 6}, {10, 8, 7.5}},
  parts = function()
    return {
      {"box", 2.5, 13.5, 2.5, 13.5, 0, 6, "station"},
      {"box", 13.5, 14.1, 4.5, 11.5, 2, 4, "amber"},
      {"box", 4.5, 11.5, 13.5, 14.1, 2, 4, "amber"},
      {"box", 5, 10, 5, 10, 6, 9, "station"},
      {"rod", 11, 4.5, 6, 11, 4.5, 14, 0.45, "dark"},
      {"sphere", 11, 4.5, 15, 1, "redlamp"},
    }
  end,
}
return model
