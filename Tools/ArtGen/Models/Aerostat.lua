-- Aerostat, for RenderModels.lua. Station models are in world coordinates from the footprint's top corner
-- (X down-right, Y down-left, Z up), in world units, 16 to a tile.
-- After the owner's drawing: a floating platform with a wide blue glass deck in a silver rim, and an antenna with a red
-- lamp. It floats, with no deck. Eight frames loop: a light runs round the rim.
local FRAMES = 8
local C = 8
local model = {
  mode = "station", a = 1, b = 1, up = 22, pad = 2, down = 2, frames = FRAMES, duration = 0.12, seams = true,
  -- Where damage strikes, in order (Design/StationStates.md): the glass's front, the rim's front, the glass's left, its
  -- middle and the underside.
  breaches = {{11, 11, 8}, {14.5, 10, 6}, {6, 12, 8}, {8, 8, 8}, {9, 9, 4}},
  parts = function(frame)
    local t = {}
    local function add(p) t[#t + 1] = p end
    add({"cylz", C, C, 3, 3, 6, "dark"})
    add({"cylz", C, C, 8.5, 5.5, 7.5, "hull"})
    add({"cylz", C, C, 7.3, 7.5, 8, "glass"})
    for i = 0, 7 do
      local a = math.rad(i * 45 + 22.5)
      local x, y = C + 8.5 * math.cos(a), C + 8.5 * math.sin(a)
      add({"box", x - 0.5, x + 0.5, y - 0.5, y + 0.5, 6, 7, i == frame - 1 and "white" or "amber"})
    end
    add({"rod", C - 5, C - 5, 7.5, C - 5, C - 5, 14, 0.35, "dark"}); add({"sphere", C - 5, C - 5, 14.5, 0.8, "redlamp"})
    return t
  end,
}
return model
