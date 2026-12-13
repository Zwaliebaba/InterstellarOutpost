-- Shipyard3, for RenderModels.lua. Station models are in world coordinates from the footprint's top corner
-- (X down-right, Y down-left, Z up), in world units, 16 to a tile.
-- After the owner's drawing: an open-space slip, two tall pylons joined by a crossbar on the right and a short pylon on the
-- left, each with a red lamp. It floats, with no deck. Sixteen frames loop: a field arcs between the pylons.
local FRAMES = 16
local model = {
  mode = "station", a = 2, b = 2, up = 46, pad = 4, frames = FRAMES, duration = 0.08, seams = true,
  -- Where damage strikes, in order (Design/StationStates.md): the crossbar, the front pylon, the short pylon, the back
  -- pylon's head and the front pylon's foot.
  breaches = {{24, 15, 20}, {25.5, 18.5, 26}, {8, 22, 14}, {22, 10, 34}, {25.5, 18.5, 4}},
  parts = function(frame)
    local t = {}
    local function add(p) t[#t + 1] = p end
    add({"rbox", 20, 24, 8, 12, 0, 36, 0.8, "station"})
    add({"rbox", 24, 28, 17, 21, 0, 32, 0.8, "station"})
    add({"rbox", 21, 27, 11, 18, 17, 23, 0.8, "dark"})
    add({"rbox", 6, 10, 20, 24, 6, 22, 0.8, "station"})
    add({"rbox", 4, 14, 22, 25, 22, 25, 0.8, "dark"})
    for _, m in ipairs({{22, 10, 36}, {26, 19, 32}, {9, 23.5, 25}}) do
      add({"rod", m[1], m[2], m[3], m[1], m[2], m[3] + 4, 0.35, "dark"}); add({"sphere", m[1], m[2], m[3] + 4.5, 0.8, "redlamp"})
    end
    -- The field: bright nodes travelling between the short pylon and the crossbar.
    for k = 0, 2 do
      local s = ((frame - 1) / FRAMES + k / 3) % 1
      local x, y, z = 10 + s * 12, 22 - s * 7, 16 + 3 * math.sin(s * math.pi)
      add({"sphere", x, y, z, 0.9, "glint", light = true})
    end
    return t
  end,
}
return model
