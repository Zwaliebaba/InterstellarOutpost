-- Shipyard1, for RenderModels.lua. Station models are in world coordinates from the footprint's top corner
-- (X down-right, Y down-left, Z up), in world units, 16 to a tile.
-- After the owner's drawing: a heavy fabrication hall, a long roofed block with a blue press standing out of its front
-- and a smaller annexe at its left, on its deck, with a beacon mast at the right corner. Eight frames loop: the press
-- comes down and goes back up.
local FRAMES = 8
local model = {
  mode = "station", a = 2, b = 2, up = 40, frames = FRAMES, duration = 0.14, seams = true,
  -- Where damage strikes, in order (Design/StationStates.md): the hall's front, the press, the annexe, the roof and the
  -- hall's right.
  breaches = {{20, 20, 10}, {22, 12, 18}, {10, 24, 5}, {12, 10, 28}, {24, 6, 12}},
  parts = function(frame)
    local t = {}
    local function add(p) t[#t + 1] = p end
    add({"rbox", 4, 22, 3, 20, 0, 24, 1.5, "station", windows = {3, 4, 0.4, 0.3, z0 = 4, z1 = 20}})
    add({"rbox", 6, 20, 5, 12, 24, 28, 1.2, "hull"})
    add({"rbox", 6, 20, 12.5, 19, 24, 27, 1.2, "hull"})
    add({"rbox", 6, 16, 20, 28, 0, 8, 1.2, "station"})
    add({"cylz", 11, 24, 3, 8, 10, "dark"})
    local drop = (frame <= 4) and (frame - 1) * 1.5 or (8 - frame + 1) * 1.5
    add({"rbox", 18, 27, 8, 15, 6, 22, 1, "blue"})
    add({"rbox", 22, 27, 9, 14, 2 + drop, 6.5, 0.8, "dark"})
    add({"box", 26.9, 27.3, 9.5, 13.5, 10 - drop, 12 - drop, "amber"})
    add({"rod", 29, 3, 0, 29, 3, 12, 0.45, "dark"}); add({"sphere", 29, 3, 12.5, 0.9, "redlamp"})
    return t
  end,
}
return model
