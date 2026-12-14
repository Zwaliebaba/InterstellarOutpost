-- Satellite, for RenderModels.lua. Station models are in world coordinates from the footprint's top corner
-- (X down-right, Y down-left, Z up), in world units, 16 to a tile.
-- After the owner's drawing: a dark instrument body with a bright nozzle under it, two blue solar wings on a boom and an
-- antenna with a red lamp. It floats, with no deck. Eight frames loop: the wings tilt to the light and back.
local FRAMES = 8
local C = 8
local model = {
  mode = "station", a = 1, b = 1, up = 30, pad = 18, down = 4, frames = FRAMES, duration = 0.2, seams = true,
  -- Where damage strikes, in order (Design/StationStates.md): the body's front, the right wing, the body's left, the left
  -- wing and the nozzle.
  breaches = {{11, 9, 14}, {20, 8, 13}, {7, 11, 14}, {-3, 8, 13}, {8, 8, 4}},
  parts = function(frame)
    local t = {}
    local function add(p) t[#t + 1] = p end
    add({"rbox", C - 3, C + 3, C - 3, C + 3, 8, 19, 1, "dark"})
    add({"box", C + 2.9, C + 3.4, C - 2, C + 2, 12, 16, "teal"})
    add({"cylz", C, C, 1.8, 4, 8, "white", lit = false})
    add({"rod", C - 13, C, 13.5, C + 13, C, 13.5, 0.35, "dark"})
    local tilt = 0.6 * math.sin((frame - 1) / FRAMES * 2 * math.pi)
    for _, side in ipairs({-1, 1}) do
      local x0, x1 = (side < 0) and C - 15 or C + 5, (side < 0) and C - 5 or C + 15
      add({"box", x0, x1, C - 2.6, C + 2.6, 13.5 - 0.4 + tilt, 13.5 + 0.4 + tilt, "solar"})
      for k = 1, 3 do add({"box", x0 + k * 2.5 - 0.2, x0 + k * 2.5 + 0.2, C - 2.6, C + 2.6, 13.6 + tilt, 14.1 + tilt, "solargrid"}) end
    end
    add({"rod", C, C, 19, C, C, 24, 0.35, "dark"}); add({"sphere", C, C, 24.5, 0.8, "redlamp"})
    return t
  end,
}
return model
