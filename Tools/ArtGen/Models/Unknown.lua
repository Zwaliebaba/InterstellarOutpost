-- Unknown, for RenderModels.lua. Station models are in world coordinates from the footprint's top corner
-- (X down-right, Y down-left, Z up), in world units, 16 to a tile.
-- After the owner's drawing: a low round pad marked with a cross, and two discs hovering over it on thin stalks, on its
-- deck. Nobody knows what it is for. Sixteen frames loop: the discs turn slowly, out of step.
local FRAMES = 16
local C = 16
local model = {
  mode = "station", a = 2, b = 2, up = 28, frames = FRAMES, duration = 0.12, seams = true,
  -- Where damage strikes, in order (Design/StationStates.md): the pad's front, the near disc, the pad's left, the far disc
  -- and the pad's right.
  breaches = {{24, 24, 3}, {23, 19, 13}, {8, 22, 3}, {13, 10, 18}, {24, 8, 3}},
  parts = function(frame)
    local t = {}
    local function add(p) t[#t + 1] = p end
    add({"cylz", C, C, 12, 0, 2.5, "dark"})
    add({"ringz", C, C, 8, 9, 2.4, 2.8, "station"})
    add({"box", C - 9, C + 9, C - 0.6, C + 0.6, 2.4, 2.8, "station"})
    add({"box", C - 0.6, C + 0.6, C - 9, C + 9, 2.4, 2.8, "station"})
    local function disc(x, y, z, r, phase)
      add({"rod", x, y, 2.5, x, y, z, 0.4, "dark"})
      add({"cylz", x, y, r, z, z + 1.2, "hull"})
      local a = math.rad((frame - 1) * 360 / FRAMES * phase)
      add({"box", x + (r - 1) * math.cos(a) - 0.5, x + (r - 1) * math.cos(a) + 0.5, y + (r - 1) * math.sin(a) - 0.5, y + (r - 1) * math.sin(a) + 0.5, z + 1.1, z + 1.5, "glint"})
    end
    disc(13, 10, 17, 5, 1)
    disc(23, 19, 12, 4.5, -1)
    return t
  end,
}
return model
