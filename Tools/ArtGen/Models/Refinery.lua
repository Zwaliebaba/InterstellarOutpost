-- Refinery, for RenderModels.lua. Station models are in world coordinates from the footprint's top corner
-- (X down-right, Y down-left, Z up), in world units, 16 to a tile.
-- After the owner's drawing: an octagonal processing tower in a wide collar on a round base, above its deck. Twelve frames
-- loop: the collar's channel glows and fades as ore runs through it.
local FRAMES = 12
local C = 16
local model = {
  mode = "station", a = 2, b = 2, up = 34, frames = FRAMES, duration = 0.12, seams = true,
  -- Where damage strikes, in order (Design/StationStates.md): the tower's front, the collar's front, the tower's left, its
  -- head and the collar's right.
  breaches = {{19, 19, 18}, {24.5, 22, 8}, {13, 20, 22}, {16, 16, 29}, {24, 12, 8}},
  parts = function(frame)
    local t = {}
    local function add(p) t[#t + 1] = p end
    add({"cylz", C, C, 11, 0, 3, "station"})
    add({"ringz", C, C, 7, 10.5, 3, 7, "station"})
    local glow = math.sin((frame - 1) / FRAMES * 2 * math.pi)
    add({"ringz", C, C, 7.3, 9.5, 6.6, 7.2, glow > 0.3 and "hot" or (glow > -0.3 and "stripe" or "rust"), light = true})
    add({"cylz", C, C, 5.5, 0, 26, "station", windows = {2.6, 3, 0.35, 0.4, z0 = 9, z1 = 24, flicker = frame}})
    for i = 0, 7 do
      local a = math.rad(i * 45)
      local x, y = C + 5.4 * math.cos(a), C + 5.4 * math.sin(a)
      add({"box", x - 0.5, x + 0.5, y - 0.5, y + 0.5, 3, 26, "dark"})
    end
    add({"cylz", C, C, 4.5, 26, 30, "dark"})
    add({"cylz", C, C, 3, 30, 31, "station"})
    return t
  end,
}
return model
