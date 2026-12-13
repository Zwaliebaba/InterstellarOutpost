-- PlasmaAccelerator, for RenderModels.lua. Station models are in world coordinates from the footprint's top corner
-- (X down-right, Y down-left, Z up), in world units, 16 to a tile.
-- After the owner's drawing: three rings round a dark core like a gyroscope, the wide one banded in amber every 40
-- degrees. It floats, with no deck. Sixteen frames loop: the wide ring spins and the two tilted rings turn round the core.
local FRAMES = 16
local C = {16, 16, 12}

local function axis(tilt, turn)
  local t, u = math.rad(tilt), math.rad(turn)
  return {math.sin(t) * math.cos(u), math.sin(t) * math.sin(u), math.cos(t)}
end

local model = {
  mode = "station", a = 2, b = 2, up = 34, pad = 4, frames = FRAMES, duration = 0.08, seams = true,
  -- Where damage strikes, in order (Design/StationStates.md): the core's front, the wide ring's front, its left, the core's
  -- top and the wide ring's right.
  breaches = {{18.2, 18.2, 12}, {25.9, 25.9, 12}, {6.1, 25.9, 12}, {16, 16, 19}, {25.9, 6.1, 12}},
  parts = function(frame)
    local spin = (frame - 1) * 360 / FRAMES
    local t = {}
    local function add(p) t[#t + 1] = p end
    -- The core: a dark drum with caps, lit at its waist.
    add({"cylz", C[1], C[2], 3, 6, 18, "dark"})
    add({"sphere", C[1], C[2], 18, 3, "dark", zmin = 18})
    add({"sphere", C[1], C[2], 6, 3, "dark"})
    add({"cylz", C[1], C[2], 3.3, 11, 13, "station", windows = {2.5, 2, 0.5, 1}})
    -- The rings: the wide one level and banded, the other two tilted and turning.
    add({"torus", C, {0, 0, 1}, 14.5, 1.7, "hull", bands = 9, bandWidth = 0.45, bandMat = "stripe", phase = spin / 4, light = true})
    add({"torus", C, axis(58, spin), 12, 1.5, "station"})
    add({"torus", C, axis(58, spin + 120), 12, 1.5, "dark"})
    return t
  end,
}
return model
