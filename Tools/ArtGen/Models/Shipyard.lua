-- Shipyard, for RenderModels.lua. Station models are in world coordinates from the footprint's top corner
-- (X down-right, Y down-left, Z up), in world units, 16 to a tile.
-- After the owner's drawing: a dark gantry on four legs over a slip lit in cyan, a control block and a white sensor dome
-- above it, and a beacon mast at the right corner. Eight frames loop: the slip's lights run forward.
local FRAMES = 8
local model = {
  mode = "station", a = 2, b = 2, up = 30, frames = FRAMES, duration = 0.12, seams = true,
  -- Where damage strikes, in order (Design/StationStates.md): the gantry's front, the left leg, the control block, the dome
  -- and the right leg.
  breaches = {{24, 18, 10}, {9, 25, 6}, {16, 13, 17}, {15, 15, 24}, {25, 8, 6}},
  parts = function(frame)
    local t = {}
    local function add(p) t[#t + 1] = p end
    for _, l in ipairs({{6, 6}, {26, 6}, {6, 26}, {26, 26}}) do add({"rbox", l[1] - 1.5, l[1] + 1.5, l[2] - 1.5, l[2] + 1.5, 0, 10, 0.6, "dark"}) end
    add({"rbox", 4, 28, 4, 9, 9, 13, 1, "dark"})
    add({"rbox", 4, 28, 23, 28, 9, 13, 1, "dark"})
    add({"rbox", 10, 22, 8, 20, 10, 18, 1.2, "panel"})
    add({"box", 21.9, 22.3, 10, 18, 13, 15, "glint"})
    add({"sphere", 16, 14, 18, 4, "white", lit = false, zmin = 18})
    -- The slip: cyan lamps along both gantry beams, a pair lit brighter running forward.
    for k = 0, 7 do
      local x = 5 + k * 3
      local mat = (k % 4 == (frame - 1) % 4) and "glint" or "teal"
      add({"box", x, x + 1.4, 8.9, 9.3, 10.5, 11.5, mat, light = true})
      add({"box", x, x + 1.4, 27.9, 28.3, 10.5, 11.5, mat, light = true})
    end
    add({"rod", 29, 3, 0, 29, 3, 12, 0.45, "dark"}); add({"sphere", 29, 3, 12.5, 0.9, "redlamp"})
    return t
  end,
}
return model
