-- Greenhouse, for RenderModels.lua. Ship models are in ship coordinates (f forward, r right, z up); station models in world
-- coordinates from the footprint's top corner. Units are world units, 16 to a tile.
local S = ...
local rb, slots = S.rb, S.slots
local model = {
  mode = "station", a = 2, b = 2, up = 14, frames = 1, duration = 0.1,
  -- Where damage strikes, in order (Design/StationStates.md): the dome's front, the side module, the base ring, the dome's left and its top.
  breaches = {{21.9, 21.9, 8.75}, {30, 26, 4}, {15, 27.5, 2}, {12.7, 24.8, 8.2}, {15, 15, 14.5}},
  parts = function()
    return {
      {"cylz", 15, 15, 12.5, 0, 3, "station"},
      {"sphere", 15, 15, 3, 11.5, "dome", zmin = 3},
      {"box", 23, 30, 23, 30, 0, 7, "station"},
      {"box", 30, 30.6, 24.5, 28.5, 2, 5, "teal"},
      {"box", 24.5, 28.5, 30, 30.6, 2, 5, "teal"},
      {"box", 25, 28, 25, 28, 7, 8.5, "station"},
    }
  end,
}
return model
