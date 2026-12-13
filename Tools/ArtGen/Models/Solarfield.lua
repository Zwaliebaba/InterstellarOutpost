-- Solarfield, for RenderModels.lua. Station models are in world coordinates from the footprint's top corner
-- (X down-right, Y down-left, Z up), in world units, 16 to a tile.
-- After the sample screen: a hub module with four solar wings, blue cells on amber frames, and a beacon mast. It floats,
-- with no deck. Six frames loop: a glint sweeps across the cells, after a pause on the first frame.
local FRAMES = 6
local WINGS = {{-11, 3, 5, 11}, {5, 11, -11, 3}, {13, 27, 5, 11}, {5, 11, 13, 27}}
local model = {
  mode = "station", a = 1, b = 1, up = 16, pad = 8, frames = FRAMES, duration = 0.12, seams = true,
  frameDurations = {1.2, 0.12, 0.12, 0.12, 0.12, 0.12},
  -- Where damage strikes, in order (Design/StationStates.md): the hub's front, the right wing, the hub's left, the back
  -- wing and the left wing.
  breaches = {{13, 10, 7}, {22, 8, 6}, {8, 13, 9}, {-5, 8, 6}, {8, 22, 6}},
  parts = function(frame)
    local sweep = -24 + (frame - 1) * 10        -- where the glint crosses, in X + Y; off the wings in the first frame
    local t = {}
    local function add(p) t[#t + 1] = p end
    for _, w in ipairs(WINGS) do
      add({"box", w[1], w[2], w[3], w[4], 5, 6, "stripe", lit = false})
      add({"box", w[1] + 1, w[2] - 1, w[3] + 1, w[4] - 1, 6, 6.3, "solar", lit = false, paint = function(x, y)
        if math.abs((x + y) - sweep) < 1.5 then return "glint" end
        if math.floor(x) % 4 == 3 or math.floor(y) % 3 == 2 then return "solargrid" end
      end})
    end
    add({"box", 3, 13, 3, 13, 0, 13, "station", windows = {3, 1.5, 0.6, 0.99, z0 = 8.5, z1 = 10}})
    add({"box", 7, 9, 7, 9, 13, 19, "station"})
    add({"sphere", 8, 8, 19.6, 0.8, "redlamp"})
    return t
  end,
}
return model
