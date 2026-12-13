-- Fusionreactor, for RenderModels.lua. Station models are in world coordinates from the footprint's top corner
-- (X down-right, Y down-left, Z up), in world units, 16 to a tile.
-- The research station as the sample screen draws it: a large glowing blue geodesic dome ringed by low modules.
-- Along the two front edges, blocks with amber windows, a light square panel and a taller corner block with a green
-- screen, and a teal-lit block at the right corner. The dome's lattice and core pulse over eight frames.
local PULSE = {0, 0.25, 0.5, 1, 1, 0.5, 0.25, 0}
local model = {
  mode = "station", a = 2, b = 2, up = 10, frames = #PULSE, duration = 0.12, seams = true,
  -- Where damage strikes, in order (Design/StationStates.md): the dome's front, the front-left and right modules, the dome's top and its left.
  breaches = {{20.9, 20.9, 8.25}, {12, 30, 3}, {30, 18, 3}, {13.5, 13.5, 14.5}, {11.6, 24.1, 8.25}},
  parts = function(frame)
    local R = 0.8
    return {
      -- The dome on its base ring.
      {"sphere", 13.5, 13.5, 2, 12.5, "energy", zmin = 2, pulse = PULSE[frame]},
      {"cylz", 13.5, 13.5, 12.8, 0, 2.2, "dark"},
      -- The left corner: a taller block with green screens.
      {"rbox", 2, 8.5, 23.5, 30, 0, 7, R, "station"},
      {"box", 3, 7, 29.6, 30.3, 2.5, 5.5, "green"},
      {"box", 8.1, 8.8, 25, 28.5, 3.5, 5.5, "green"},
      -- Along the front-left edge: an amber block, a light panel, an amber corner block.
      {"rbox", 9, 15.5, 25, 30, 0, 4.5, R, "station"},
      {"box", 10, 14.5, 29.6, 30.3, 1.5, 3, "amber"},
      {"rbox", 16, 19.5, 25.5, 30, 0, 4, R, "station"},
      {"box", 16.5, 19, 29.6, 30.3, 1, 3, "white"},
      {"rbox", 20, 30, 24, 30, 0, 4.5, R, "station"},
      {"box", 21.5, 28.5, 29.6, 30.3, 1.5, 3, "amber"},
      {"box", 29.6, 30.3, 25, 29, 1.5, 3, "amber"},
      -- Along the front-right edge: an amber block and a teal-lit block at the right corner.
      {"rbox", 25, 30, 13, 23.5, 0, 4.5, R, "station"},
      {"box", 29.6, 30.3, 14.5, 22, 1.5, 3, "amber"},
      {"rbox", 23.5, 30, 2, 8.5, 0, 6, R, "station"},
      {"box", 29.6, 30.3, 3.5, 7, 2, 4.5, "teal"},
    }
  end,
}
return model
