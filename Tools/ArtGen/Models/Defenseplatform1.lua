-- Defenseplatform1, for RenderModels.lua. Station models are in world coordinates from the footprint's top corner
-- (X down-right, Y down-left, Z up), in world units, 16 to a tile.
-- After the owner's drawing: a tall grooved column on a heavy base, with a turret at its head and an antenna with a red
-- lamp. It floats, with no deck. Sixteen frames loop: the turret sweeps round.
local FRAMES = 16
local C = 8
local model = {
  mode = "station", a = 1, b = 1, up = 52, frames = FRAMES, duration = 0.1, seams = true,
  -- Where damage strikes, in order (Design/StationStates.md): the column's front, the base, the turret, the column's left
  -- and the base's right.
  breaches = {{10.6, 10.6, 18}, {13, 9, 3}, {10, 10, 31}, {6, 10.5, 24}, {9, 13, 3}},
  parts = function(frame)
    local t = {}
    local function add(p) t[#t + 1] = p end
    add({"rbox", 2.5, 13.5, 2.5, 13.5, 0, 6, 1.2, "station"})
    add({"box", 13.3, 13.8, 5, 11, 2, 4, "amber"})
    add({"box", 5, 11, 13.3, 13.8, 2, 4, "amber"})
    add({"cylz", C, C, 4.2, 6, 9, "dark"})
    add({"cylz", C, C, 3.4, 9, 28, "station"})
    for i = 0, 5 do
      local a = math.rad(i * 60 + 15)
      add({"box", C + 3.3 * math.cos(a) - 0.4, C + 3.3 * math.cos(a) + 0.4, C + 3.3 * math.sin(a) - 0.4, C + 3.3 * math.sin(a) + 0.4, 10, 27, "dark"})
    end
    add({"cylz", C, C, 4.2, 28, 30, "dark"})
    -- The turret: a head and two barrels, turning.
    local a = math.rad((frame - 1) * 360 / FRAMES)
    local fx, fy = math.cos(a), math.sin(a)
    add({"rbox", C - 2.8, C + 2.8, C - 2.8, C + 2.8, 30, 34, 1, "station"})
    for _, side in ipairs({-1, 1}) do
      local ox, oy = -fy * side * 1.2, fx * side * 1.2
      add({"rod", C + ox, C + oy, 32, C + ox + fx * 7, C + oy + fy * 7, 32, 0.5, "dark"})
    end
    add({"box", C - 0.6, C + 0.6, C - 0.6, C + 0.6, 34, 35, "glint"})
    add({"rod", C - 1.5, C + 1.5, 34, C - 1.5, C + 1.5, 41, 0.35, "dark"}); add({"sphere", C - 1.5, C + 1.5, 41.5, 0.8, "redlamp"})
    return t
  end,
}
return model
