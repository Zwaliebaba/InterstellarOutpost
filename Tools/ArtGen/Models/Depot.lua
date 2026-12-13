-- Depot, for RenderModels.lua. Station models are in world coordinates from the footprint's top corner
-- (X down-right, Y down-left, Z up), in world units, 16 to a tile.
-- After the owner's drawing: a tall storage tank with a pump house on its side, rows of green and blue cargo containers
-- along its front, and a beacon mast at the left corner. Eight frames loop: a crane arm on the tank swings over the
-- containers and back.
local FRAMES = 8
local model = {
  mode = "station", a = 2, b = 2, up = 34, frames = FRAMES, duration = 0.18, seams = true,
  -- Where damage strikes, in order (Design/StationStates.md): the tank's front, the blue containers, the green ones, the
  -- tank's top and the pump house.
  breaches = {{21.5, 15.5, 14}, {24, 24, 5}, {10, 25, 5}, {17, 11, 24}, {25.5, 9, 9}},
  parts = function(frame)
    local t = {}
    local function add(p) t[#t + 1] = p end
    add({"cylz", 17, 11, 6, 0, 22, "station", windows = {3, 4, 0.3, 0.25, z0 = 4, z1 = 20}})
    add({"cylz", 17, 11, 6.3, 21, 22.5, "dark"})
    add({"sphere", 17, 11, 21, 5.2, "station", zmin = 22})
    add({"rbox", 22, 27, 5, 13, 0, 12, 1, "station"})
    add({"box", 26.6, 27.3, 7, 11, 6, 9, "teal"})
    -- The containers: green on the left, blue on the right, two rows of two.
    for _, c in ipairs({{5, 20, "green"}, {10.5, 20, "green"}, {6, 25.5, "green"}, {18, 19, "blue"}, {23.5, 19, "blue"}, {19, 24.5, "blue"}}) do
      add({"rbox", c[1], c[1] + 5, c[2], c[2] + 5, 0, 4.5, 0.6, c[3]})
      add({"box", c[1] + 0.5, c[1] + 4.5, c[2] + 4.9, c[2] + 5.2, 1, 3.5, "dark"})
    end
    -- The crane: a mast on the tank's top and an arm that swings.
    local swing = math.rad(100 + 50 * math.sin((frame - 1) / FRAMES * 2 * math.pi))
    add({"rod", 17, 11, 26, 17, 11, 29, 0.5, "dark"})
    add({"rod", 17, 11, 29, 17 + 9 * math.cos(swing), 11 + 9 * math.sin(swing), 28, 0.45, "yellow", lit = false})
    add({"rod", 3, 26, 0, 3, 26, 12, 0.45, "dark"}); add({"sphere", 3, 26, 12.5, 0.9, "redlamp"})
    return t
  end,
}
return model
