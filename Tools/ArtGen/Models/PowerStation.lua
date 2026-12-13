-- PowerStation, for RenderModels.lua. Station models are in world coordinates from the footprint's top corner
-- (X down-right, Y down-left, Z up), in world units, 16 to a tile.
-- The power station as the sample screen draws it: chunky bevelled blocks, no chimneys. A row of four low blocks
-- along the front with amber slots, a tall stacked cluster at the back, and a large block on the right with a
-- red-lit window strip, a screen on its roof and amber windows down its side. Red beacon masts on two deck corners.
local model = {
  mode = "station", a = 5, b = 5, up = 40, frames = 1, duration = 0.1, seams = true,
  parts = function()
    local R = 1.4
    local t = {
      -- The tall cluster at the back left.
      {"rbox", 10, 26, 10, 30, 0, 42, R, "station"},
      {"rbox", 22, 40, 8, 26, 0, 38, R, "station"},
      {"rbox", 13, 37, 12, 27, 38, 46, R, "station"},
      {"rbox", 8, 25, 30, 53, 0, 30, R, "station"},
      {"rbox", 26, 40, 26, 53, 0, 35, R, "station"},
      -- The large block on the right, and the screen on its roof.
      {"rbox", 40, 74, 16, 53, 0, 26, R, "station"},
      {"rbox", 52, 65, 21, 34, 25, 30, 1, "station"},
      {"box", 54, 63, 23, 32, 29.9, 30.3, "dark"},
      {"box", 55.5, 57, 25, 27, 30.2, 30.5, "teal"},
      {"box", 59.5, 61, 25, 27, 30.2, 30.5, "teal"},
      {"box", 56, 61, 29, 30.5, 30.2, 30.5, "teal"},
      -- The red-lit window strip on its left face, four bright panes in a red frame.
      {"box", 45, 67, 52.6, 53.4, 16, 23.5, "red"},
      {"box", 46.5, 50, 53.2, 53.7, 17, 22.5, "amber"},
      {"box", 51.5, 55, 53.2, 53.7, 17, 22.5, "amber"},
      {"box", 56.5, 60, 53.2, 53.7, 17, 22.5, "amber"},
      {"box", 61.5, 65, 53.2, 53.7, 17, 22.5, "amber"},
      -- Amber windows down its right face.
      {"box", 73.6, 74.4, 20, 30, 15, 18, "amber"},
      {"box", 73.6, 74.4, 36, 48, 9, 11, "amber"},
      -- A dark vent on the cluster, above the front row.
      {"box", 12, 21, 52.6, 53.4, 20, 24, "dark"},
      {"box", 29, 37, 52.6, 53.4, 26, 29, "dark"},
      -- Beacon masts.
      {"rod", 5, 75, 0, 5, 75, 13, 0.5, "dark"}, {"sphere", 5, 75, 14, 1.1, "redlamp"},
      {"rod", 75, 5, 0, 75, 5, 13, 0.5, "dark"}, {"sphere", 75, 5, 14, 1.1, "redlamp"},
    }
    -- The front row: four low blocks with a wide slot over a narrow one on each front face.
    for i, x0 in ipairs({6, 23, 40, 57}) do
      t[#t + 1] = {"rbox", x0, x0 + 16, 54, 73, 0, 15, R, "station"}
      t[#t + 1] = {"box", x0 + 3, x0 + 13, 72.6, 73.4, 9, 11, "amber"}
      t[#t + 1] = {"box", x0 + 5.5, x0 + 10.5, 72.6, 73.4, 3.5, 5, "amber"}
      if i == 4 then t[#t + 1] = {"box", 72.6, 73.4, 58, 69, 6, 8, "amber"} end
    end
    t[#t + 1] = {"box", 59, 70, 58, 62, 14.8, 15.4, "dark"}
    return t
  end,
}
return model
