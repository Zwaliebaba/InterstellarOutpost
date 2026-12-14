-- Biosphere, for RenderModels.lua. Station models are in world coordinates from the footprint's top corner
-- (X down-right, Y down-left, Z up), in world units, 16 to a tile.
-- After the owner's drawing: a green geodesic dome over planting, on a saucer with a ring of amber lights, on a short
-- stalk above its deck, with a beacon mast at the left corner. Eight frames loop: the saucer's lights chase round it.
local FRAMES = 8
local C = 16
local model = {
  mode = "station", a = 2, b = 2, up = 26, frames = FRAMES, duration = 0.12, seams = true,
  -- Where damage strikes, in order (Design/StationStates.md): the dome's front, the saucer's front, the dome's left, its top
  -- and the saucer's right.
  breaches = {{21.6, 21.6, 14}, {24.5, 24.5, 9}, {11, 25, 13}, {16, 16, 19}, {26.5, 13, 9}},
  parts = function(frame)
    local t = {}
    local function add(p) t[#t + 1] = p end
    add({"cylz", C, C, 3.5, 0, 7, "dark"})
    add({"cylz", C, C, 6, 5, 7.5, "station"})
    add({"cylz", C, C, 12.5, 7, 10.5, "station"})
    add({"cylz", C, C, 13.2, 8, 9.5, "dark"})
    for i = 0, 15 do
      local a = math.rad(i * 22.5)
      local x, y = C + 13.3 * math.cos(a), C + 13.3 * math.sin(a)
      add({"box", x - 0.6, x + 0.6, y - 0.6, y + 0.6, 8.3, 9.2, (i - frame) % 4 == 0 and "white" or "amber"})
    end
    add({"sphere", C, C, 9, 10.5, "dome", zmin = 10.5})
    add({"rod", 3, 29, 0, 3, 29, 11, 0.45, "dark"}); add({"sphere", 3, 29, 11.5, 0.9, "redlamp", darkBlink = false})
    return t
  end,
}
return model
