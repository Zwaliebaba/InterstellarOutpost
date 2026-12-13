-- Mine, for RenderModels.lua. Station models are in world coordinates from the footprint's top corner
-- (X down-right, Y down-left, Z up), in world units, 16 to a tile.
-- After the owner's drawing: an ore processing works. A hall with a big extractor fan in its roof, a tall chimney behind,
-- blue ore tanks along its front and a loading ramp, on its deck, with a beacon mast at the right corner. Eight frames
-- loop: the fan turns.
local FRAMES = 8
local model = {
  mode = "station", a = 2, b = 2, up = 34, frames = FRAMES, duration = 0.08, seams = true,
  -- Where damage strikes, in order (Design/StationStates.md): the hall's front, the tanks, the fan, the chimney and the
  -- hall's left.
  breaches = {{22, 16, 8}, {24, 22, 3}, {15, 15, 15}, {8, 8, 22}, {10, 22, 8}},
  parts = function(frame)
    local t = {}
    local function add(p) t[#t + 1] = p end
    add({"rbox", 6, 26, 6, 22, 0, 12, 1.5, "station", windows = {3, 3, 0.35, 0.3, z0 = 3, z1 = 10}})
    add({"rbox", 4, 14, 4, 13, 12, 17, 1.2, "hull"})
    add({"cylz", 8, 8, 2.5, 17, 28, "station"})
    add({"cylz", 8, 8, 2.8, 26, 28, "dark"})
    add({"cylz", 17, 16, 5, 11.5, 13, "dark"})
    for k = 0, 3 do
      local a = math.rad(k * 90 + (frame - 1) * 90 / FRAMES)
      add({"rod", 17, 16, 13.1, 17 + 4.3 * math.cos(a), 16 + 4.3 * math.sin(a), 13.1, 0.7, "station"})
    end
    add({"cylz", 17, 16, 0.9, 13, 14, "station"})
    for k = 0, 1 do add({"cylf", 18, 28, 22.5 + k * 4, 2, 2, "blue"}) end
    add({"box", 26.9, 27.3, 8, 14, 5, 7, "amber"})
    add({"box", 10, 18, 22, 28, 0, 1.5, "dark"})
    add({"rod", 29, 3, 0, 29, 3, 12, 0.45, "dark"}); add({"sphere", 29, 3, 12.5, 0.9, "redlamp"})
    return t
  end,
}
return model
