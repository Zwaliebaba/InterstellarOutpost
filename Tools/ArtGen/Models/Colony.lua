-- Colony, for RenderModels.lua. Station models are in world coordinates from the footprint's top corner
-- (X down-right, Y down-left, Z up), in world units, 16 to a tile.
-- After the owner's drawing: a column through a wide ring of lit windows, with an antenna and a red lamp. It floats, with
-- no deck. Sixteen frames loop: the ring turns, for its gravity.
local FRAMES = 16
local C = 8
local model = {
  mode = "station", a = 1, b = 1, up = 34, pad = 8, down = 8, frames = FRAMES, duration = 0.1, seams = true,
  -- Where damage strikes, in order (Design/StationStates.md): the ring's front, the column above it, the ring's left, the
  -- column below and the ring's right.
  breaches = {{17, 17, 8}, {10.5, 10.5, 15}, {2, 18, 8}, {10, 10, 1}, {18, 2, 8}},
  parts = function(frame)
    local t = {}
    local function add(p) t[#t + 1] = p end
    add({"cylz", C, C, 2.6, -5, 20, "station"})
    add({"cylz", C, C, 3, 18, 20, "dark"})
    add({"cylz", C, C, 1.6, -7, -5, "dark"})
    add({"ringz", C, C, 9, 13, 6, 10, "hull", windows = {2.2, 4, 0.5, 0.45, z0 = 7, z1 = 9, flicker = frame}})
    add({"ringz", C, C, 9, 13.2, 7.6, 8.4, "dark"})
    for i = 0, 3 do
      local a = math.rad(i * 90 + (frame - 1) * 90 / FRAMES)
      add({"rod", C + 2.6 * math.cos(a), C + 2.6 * math.sin(a), 8, C + 9 * math.cos(a), C + 9 * math.sin(a), 8, 0.6, "dark"})
    end
    add({"rod", C, C, 20, C, C, 25, 0.35, "dark"}); add({"sphere", C, C, 25.5, 0.8, "redlamp"})
    return t
  end,
}
return model
