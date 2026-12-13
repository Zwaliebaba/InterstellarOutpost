-- Construction, for RenderModels.lua. Station models are in world coordinates from the footprint's top corner
-- (X down-right, Y down-left, Z up), in world units, 16 to a tile.
-- After the owner's drawing: a station frame half built, two tall columns crossed by two long beams, with a red lamp on
-- the taller column. It floats, with no deck. Fourteen frames loop: welding sparks flash at the left joint, then the right.
local FRAMES = 14
local model = {
  mode = "station", a = 2, b = 2, up = 40, pad = 4, frames = FRAMES, duration = 0.08, seams = true,
  -- Where damage strikes, in order (Design/StationStates.md): the front beam, the right column, the back beam, the left
  -- column's head and the right column's foot.
  breaches = {{22, 18, 14}, {23, 11, 22}, {12, 22, 20}, {11, 17, 30}, {23, 11, 6}},
  parts = function(frame)
    local t = {}
    local function add(p) t[#t + 1] = p end
    add({"rbox", 9, 13, 15, 19, 2, 32, 1, "station"})
    add({"rbox", 21, 25, 9, 13, 0, 26, 1, "station"})
    add({"rbox", 0, 32, 16, 20, 18, 22, 1, "dark"})
    add({"rbox", 6, 32, 6, 10, 10, 14, 1, "dark"})
    add({"box", 6, 32, 9.9, 10.3, 11.5, 12.5, "amber"})
    add({"rod", 11, 17, 32, 11, 17, 37, 0.35, "dark"}); add({"sphere", 11, 17, 37.5, 0.8, "redlamp"})
    -- Sparks: three frames bright at each joint in turn.
    local function spark(x, y, z, on)
      if on then add({"sphere", x, y, z, 1.1, "white", wake = 0.9}); add({"sphere", x + 1.2, y + 1.6, z - 1, 0.6, "amber"}) end
    end
    spark(11, 20.3, 20, frame >= 2 and frame <= 4)
    spark(23, 13.3, 12, frame >= 9 and frame <= 11)
    return t
  end,
}
return model
