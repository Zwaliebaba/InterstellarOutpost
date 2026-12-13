-- Spacestation, for RenderModels.lua. Station models are in world coordinates from the footprint's top corner
-- (X down-right, Y down-left, Z up), in world units, 16 to a tile.
-- After the owner's drawing: the colony's traffic control, low on its deck. A control block with a green screen and a
-- roof module, three spherical tanks beside it, and a beacon mast at the left corner. Four frames loop: the screen's
-- trace moves and the beacon blinks.
local model = {
  mode = "station", a = 2, b = 2, up = 22, frames = 4, duration = 0.3, seams = true,
  -- Where damage strikes, in order (Design/StationStates.md): the control block's front, a tank, its roof module, the
  -- second tank and the block's right.
  breaches = {{17, 21, 5}, {23, 23, 5}, {14, 13, 12}, {19.5, 26, 4}, {21, 12, 5}},
  parts = function(frame)
    local t = {}
    local function add(p) t[#t + 1] = p end
    add({"rbox", 8, 21, 8, 21, 0, 8, 1.2, "station"})
    add({"rbox", 10, 18, 10, 17, 8, 12.5, 1, "station"})
    add({"box", 11, 17, 20.6, 21.3, 3, 6.5, "black"})
    add({"box", 11.5 + (frame - 1) * 1.2, 12.7 + (frame - 1) * 1.2, 20.9, 21.5, 3.5, 6, "green", light = true})
    add({"box", 12, 16, 20.9, 21.4, 4.5, 5, "green", light = true})
    add({"box", 20.6, 21.3, 11, 18, 4, 6, "amber"})
    add({"box", 12, 16, 12, 15, 12.4, 13, "teal"})
    add({"sphere", 24, 21, 4, 4, "station"})
    add({"sphere", 20, 26, 3.5, 3.5, "station"})
    add({"sphere", 25, 14, 3.5, 3.2, "station"})
    add({"rod", 3, 28, 0, 3, 28, 11, 0.45, "dark"}); add({"sphere", 3, 28, 11.5, 0.9, frame <= 2 and "redlamp" or "deadlamp"})
    return t
  end,
}
return model
