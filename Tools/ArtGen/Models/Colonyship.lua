-- Colonyship, for RenderModels.lua. Ship models are in ship coordinates (f forward, r right, z up); station models in world
-- coordinates from the footprint's top corner. Units are world units, 16 to a tile.
local S = ...
local rb, slots = S.rb, S.slots
local model = {
  canvas = {120, 100}, origin = {60, 54},
  engine = {-29.5, 0, 5.5}, gun = {27.5, 0, 5.5}, pivot = {0, 0, 6}, glowWidth = 3, glowOffsets = {0}, glowLen = 1.2,
  parts = (function()
    local t = {
      rb(-14, 27.5, 8, 0, 11, 4, "hull", {stripeTop = true}),
      rb(-27, -13.5, 8, 0, 11, 4, "hull"),
      rb(-22, -6, 5.5, 10.5, 15, 2.5, "hull"),
      {"cylf", -29.5, -27, 0, 5.5, 3.5, "dark"},
      {"box", -6.4, -5.8, -3.5, 3.5, 12, 13.5, "window"},
    }
    for _, f in ipairs({-2, 2, 6, 10}) do
      t[#t + 1] = {"sphere", f, 7.6, 2.6, 0.9, "amber"}
      t[#t + 1] = {"sphere", f, -7.6, 2.6, 0.9, "amber"}
    end
    return t
  end)(),
}
return model
