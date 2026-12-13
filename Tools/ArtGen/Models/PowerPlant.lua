-- PowerPlant, for RenderModels.lua. Station models are in world coordinates from the footprint's top corner
-- (X down-right, Y down-left, Z up), in world units, 16 to a tile.
-- The small power plant, the PowerStation's block style at 2x2 and without chimneys: two low blocks along the front
-- with amber slots, a tall block at the back, and a block on the right with a red-lit window strip, a roof screen
-- and an amber side window. Red beacon masts on two deck corners.
local model = {
  mode = "station", a = 2, b = 2, up = 24, frames = 1, duration = 0.1, seams = true,
  -- Where damage strikes, in order (Design/StationStates.md): the low block's two front faces, the tall block's front, the low roof and the tall block's cap.
  breaches = {{29, 12, 8}, {22, 20, 6}, {10, 19, 12}, {22, 10, 13}, {9, 9, 22}},
  parts = function()
    local R = 1
    local t = {
      -- The tall block at the back left, with its cap.
      {"rbox", 4, 15, 4, 19, 0, 19, R, "station"},
      {"rbox", 5, 13, 5, 13, 18.5, 22, R, "station"},
      -- The block on the right, its screen and its windows.
      {"rbox", 15, 29, 4, 20, 0, 13, R, "station"},
      {"rbox", 19, 26, 7, 14, 12.5, 15, 0.6, "station"},
      {"box", 20, 25, 8, 13, 14.9, 15.3, "dark"},
      {"box", 21, 22, 9, 10.5, 15.2, 15.5, "teal"},
      {"box", 23, 24, 9, 10.5, 15.2, 15.5, "teal"},
      {"box", 21, 24, 11.5, 12.3, 15.2, 15.5, "teal"},
      {"box", 17, 28, 19.6, 20.4, 8.5, 12.5, "red"},
      {"box", 18, 20.5, 20.2, 20.7, 9.2, 11.8, "amber"},
      {"box", 21.3, 23.8, 20.2, 20.7, 9.2, 11.8, "amber"},
      {"box", 24.6, 27.1, 20.2, 20.7, 9.2, 11.8, "amber"},
      {"box", 28.6, 29.4, 7, 16, 5, 7, "amber"},
      -- A dark vent on the tall block, above the front row.
      {"box", 6, 12, 18.6, 19.4, 11, 14, "dark"},
      -- Beacon masts.
      {"rod", 3, 29, 0, 3, 29, 9, 0.5, "dark"}, {"sphere", 3, 29, 10, 1, "redlamp"},
      {"rod", 29, 3, 0, 29, 3, 9, 0.5, "dark"}, {"sphere", 29, 3, 10, 1, "redlamp"},
    }
    -- The front row: two low blocks with an amber slot on each front face.
    for i, x0 in ipairs({4, 17}) do
      t[#t + 1] = {"rbox", x0, x0 + 12, 21, 29, 0, 8, R, "station"}
      t[#t + 1] = {"box", x0 + 2, x0 + 10, 28.6, 29.4, 4, 5.5, "amber"}
      if i == 2 then t[#t + 1] = {"box", 28.6, 29.4, 23, 27, 3, 4.5, "amber"} end
    end
    return t
  end,
}
return model
