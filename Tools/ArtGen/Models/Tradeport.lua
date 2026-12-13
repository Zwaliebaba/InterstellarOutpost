-- Tradeport, for RenderModels.lua. Station models are in world coordinates from the footprint's top corner
-- (X down-right, Y down-left, Z up), in world units, 16 to a tile.
-- After the owner's drawing: a cross of four docking arms with amber stripes along their tops round a hub with a mast,
-- and a cone hanging under it. It floats, with no deck. Eight frames loop: lights run out along the arms.
local FRAMES = 8
local C = 8
local model = {
  mode = "station", a = 1, b = 1, up = 28, pad = 14, down = 6, frames = FRAMES, duration = 0.12, seams = true,
  -- Where damage strikes, in order (Design/StationStates.md): the front-right arm, the front-left arm, the hub, the back-left
  -- arm and the cone.
  breaches = {{17, 8, 9}, {8, 17, 9}, {10, 10, 12}, {-1, 8, 9}, {9, 9, 0}},
  parts = function(frame)
    local t = {}
    local function add(p) t[#t + 1] = p end
    add({"rbox", C - 12, C + 12, C - 2.6, C + 2.6, 5.5, 9.5, 0.8, "station"})
    add({"rbox", C - 2.6, C + 2.6, C - 12, C + 12, 5.5, 9.5, 0.8, "station"})
    add({"box", C - 11.5, C + 11.5, C - 0.5, C + 0.5, 9.4, 9.8, "yellow", lit = false})
    add({"box", C - 0.5, C + 0.5, C - 11.5, C + 11.5, 9.4, 9.8, "yellow", lit = false})
    -- Running lights on the arms' front faces, moving out from the hub.
    for k = 1, 4 do
      local d = 2 + k * 2.3
      local lit = (k == (frame - 1) % 4 + 1) and "white" or "amber"
      add({"box", C + d - 0.5, C + d + 0.5, C + 2.5, C + 2.9, 6.8, 8, lit})
      add({"box", C + 2.5, C + 2.9, C + d - 0.5, C + d + 0.5, 6.8, 8, lit})
    end
    add({"cylz", C, C, 3.8, 4, 12, "station"})
    add({"cylz", C, C, 3, 12, 13, "dark"})
    add({"cylz", C, C, 2.6, 1.5, 4, "dark"})
    add({"cylz", C, C, 1.6, -2, 1.5, "dark"})
    add({"rod", C, C, 13, C, C, 18, 0.35, "dark"}); add({"sphere", C, C, 18.5, 0.8, "redlamp"})
    return t
  end,
}
return model
