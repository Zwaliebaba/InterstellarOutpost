-- Radar, for RenderModels.lua. Ship models are in ship coordinates (f forward, r right, z up); station models in world
-- coordinates from the footprint's top corner. Units are world units, 16 to a tile.
local S = ...
local rb, slots = S.rb, S.slots
local RADAR_EL = math.rad(35)
local model = {
  mode = "station", a = 2, b = 2, up = 46, frames = 16, duration = 0.12,
  -- Where damage strikes, in order (Design/StationStates.md): the base's two front faces, its roof, the mast and the front corner.
  breaches = {{27, 16, 5}, {16, 27, 6}, {10, 10, 9}, {18.1, 18.1, 13}, {24, 24, 9}},
  parts = function(fr)
    local yaw = math.rad((fr - 1) * 22.5 + 45)
    local ax = {math.cos(RADAR_EL) * math.cos(yaw), math.cos(RADAR_EL) * math.sin(yaw), math.sin(RADAR_EL)}
    local v = {16 - ax[1] * 2, 16 - ax[2] * 2, 21 - ax[3] * 2}
    return {
      {"box", 5, 27, 5, 27, 0, 9, "station"},
      {"box", 27, 27.6, 8, 24, 3, 5.5, "amber"},
      {"box", 8, 24, 27, 27.6, 3, 5.5, "amber"},
      {"box", 8, 14, 18, 25, 9, 12, "station"},
      {"box", 20, 23, 9, 13, 9, 11, "teal"},
      {"cylz", 16, 16, 3, 9, 17, "station"},
      {"box", 14, 18, 14, 18, 16, 19, "station"},
      {"dish", v, ax, 9, 3, "dish"},
      {"rod", v[1], v[2], v[3], v[1] + ax[1] * 6, v[2] + ax[2] * 6, v[3] + ax[3] * 6, 0.6, "dark"},
      {"sphere", v[1] + ax[1] * 6.5, v[2] + ax[2] * 6.5, v[3] + ax[3] * 6.5, 1, "dark"},
      {"rod", 7.5, 7.5, 9, 7.5, 7.5, 18, 0.5, "dark"},
      {"sphere", 7.5, 7.5, 19, 1, "redlamp"},
    }
  end,
}
return model
