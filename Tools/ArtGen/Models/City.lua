-- City, for RenderModels.lua. Station models are in world coordinates from the footprint's top corner
-- (X down-right, Y down-left, Z up), in world units, 16 to a tile.
-- After the owner's drawing: a hollow tower of lit windows, open at the top so its inner wall shows, on a stepped cone
-- above its deck, with a beacon mast at the right corner. Four frames loop: a few windows go on and off.
local C = 15
local model = {
  mode = "station", a = 2, b = 2, up = 44, frames = 4, duration = 0.4, seams = true,
  -- Where damage strikes, in order (Design/StationStates.md): the tower's front, its left, the cone, the rim and the right.
  breaches = {{23.5, 23.5, 22}, {9, 26, 26}, {19, 19, 8}, {15, 26.5, 32}, {26, 10, 18}},
  parts = function(frame)
    local t = {}
    local function add(p) t[#t + 1] = p end
    add({"cylz", C, C, 3, 0, 4, "dark"})
    add({"cylz", C, C, 5, 4, 8, "station", windows = {2.5, 2, 0.45, 0.5, z0 = 4.5, z1 = 7.5, flicker = frame}})
    add({"cylz", C, C, 8, 8, 12, "station"})
    add({"ringz", C, C, 9.5, 12, 12, 33, "station", windows = {2.4, 2.4, 0.5, 0.5, z0 = 13, z1 = 32, flicker = frame}})
    add({"ringz", C, C, 9.5, 12.4, 33, 34, "hull"})
    add({"cylz", C, C, 9.6, 14, 14.5, "dark"})
    add({"rod", 29, 3, 0, 29, 3, 10, 0.45, "dark"}); add({"sphere", 29, 3, 10.5, 0.9, "redlamp"})
    return t
  end,
}
return model
