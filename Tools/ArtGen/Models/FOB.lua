-- FOB, for RenderModels.lua. Station models are in world coordinates from the footprint's top corner
-- (X down-right, Y down-left, Z up), in world units, 16 to a tile.
-- After the owner's drawing: a forward operating base. Stepped barracks with amber lamps along their roofs, a tower with a
-- white sensor dome behind them and two green vehicle bays in front, on its deck, with a beacon mast at the left corner.
-- Eight frames loop: the dome's lamp blinks and a bay's light comes on.
local FRAMES = 8
local model = {
  mode = "station", a = 2, b = 2, up = 32, frames = FRAMES, duration = 0.2, seams = true,
  -- Where damage strikes, in order (Design/StationStates.md): the front barracks, a bay, the upper barracks, the tower and
  -- the second bay.
  breaches = {{20, 19, 7}, {10, 24, 3}, {16, 13, 12}, {11, 10, 20}, {17, 25, 3}},
  parts = function(frame)
    local t = {}
    local function add(p) t[#t + 1] = p end
    add({"rbox", 10, 26, 6, 20, 0, 6, 1, "station"})
    add({"rbox", 10, 22, 6, 15, 6, 11, 1, "station"})
    add({"rbox", 7, 15, 6, 13, 11, 16, 1, "station"})
    for _, r in ipairs({{25.9, 6}, {21.9, 11}, {14.9, 16}}) do
      for k = 0, 2 do add({"box", r[1], r[1] + 0.4, 8 + k * 3, 9 + k * 3, r[2] - 2, r[2] - 1, "amber"}) end
    end
    add({"cylz", 10, 9, 3, 16, 23, "station"})
    add({"sphere", 10, 9, 23, 3, "white", lit = false, zmin = 23})
    add({"sphere", 10, 9, 26.3, 0.6, frame <= 4 and "redlamp" or "deadlamp"})
    for _, b in ipairs({{6, 21}, {14, 22}}) do
      add({"rbox", b[1], b[1] + 7, b[2], b[2] + 6, 0, 3.5, 0.6, "green"})
      add({"box", b[1] + 1, b[1] + 6, b[2] + 5.9, b[2] + 6.3, 0.5, 3, (b[1] == 14 and frame > 4) and "white" or "dark"})
    end
    add({"rod", 3, 28, 0, 3, 28, 11, 0.45, "dark"}); add({"sphere", 3, 28, 11.5, 0.9, "redlamp"})
    return t
  end,
}
return model
