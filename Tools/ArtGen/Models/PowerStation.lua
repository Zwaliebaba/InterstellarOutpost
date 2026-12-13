-- PowerStation, for RenderModels.lua. Station models are in world coordinates from the footprint's top corner
-- (X down-right, Y down-left, Z up), in world units, 16 to a tile.
-- The power station after the owner's picture: a glowing glass reactor dome under a segmented cap, ringed by
-- rounded modules with red-framed vents and grilled roofs. A battery block with a lightning panel on the right,
-- antenna masts with red lamps and a sensor sphere at the back, and solar arrays on trusses along the front edges.
-- It floats, with no deck. Eight frames loop: the dome pulses, a light runs along the cyan lights at the front, the lightning
-- panel flashes at the pulse's peak and the masts' lamps blink out of step.
local FRAMES = 8
local PULSE = {0, 0.3, 0.65, 1, 0.65, 0.3, 0, 0}
local R = 1.4

-- A red-framed vent with two amber bars, on a face looking +Y (the front-left) or +X (the front-right).
local function vent(t, face, at, a0, a1, z0, z1)
  local zb = (z1 - z0) / 5
  if face == "y" then
    t[#t + 1] = {"box", a0, a1, at - 0.4, at + 0.4, z0, z1, "hot"}
    t[#t + 1] = {"box", a0 + 1, a1 - 1, at, at + 0.6, z0 + zb, z0 + 2 * zb, "amber"}
    t[#t + 1] = {"box", a0 + 1, a1 - 1, at, at + 0.6, z0 + 3 * zb, z0 + 4 * zb, "amber"}
  else
    t[#t + 1] = {"box", at - 0.4, at + 0.4, a0, a1, z0, z1, "hot"}
    t[#t + 1] = {"box", at, at + 0.6, a0 + 1, a1 - 1, z0 + zb, z0 + 2 * zb, "amber"}
    t[#t + 1] = {"box", at, at + 0.6, a0 + 1, a1 - 1, z0 + 3 * zb, z0 + 4 * zb, "amber"}
  end
end

-- A dark grille on a roof at height z: a dark panel crossed by n light bars along X.
local function grille(t, x0, x1, y0, y1, z, n)
  t[#t + 1] = {"box", x0, x1, y0, y1, z - 0.1, z + 0.3, "grille"}
  local step = (y1 - y0) / (n + 1)
  for i = 1, n do
    t[#t + 1] = {"box", x0 + 0.8, x1 - 0.8, y0 + i * step - 0.35, y0 + i * step + 0.35, z, z + 0.45, "dark"}
  end
end

-- A solar array: two framed panels of blue cells on a spar, its long side along X ("x") or along Y ("y").
local function array(t, along, a0, b0)
  local mid = b0 + 4
  if along == "x" then t[#t + 1] = {"box", a0 + 1, a0 + 24, mid - 0.7, mid + 0.7, 2.5, 3.6, "dark"}
  else t[#t + 1] = {"box", mid - 0.7, mid + 0.7, a0 + 1, a0 + 24, 2.5, 3.6, "dark"} end
  for i = 0, 1 do
    local a = a0 + i * 13
    local x0, x1, y0, y1
    if along == "x" then x0, x1, y0, y1 = a, a + 12, b0, b0 + 8 else x0, x1, y0, y1 = b0, b0 + 8, a, a + 12 end
    t[#t + 1] = {"box", x0, x1, y0, y1, 3.6, 4.5, "yellow"}
    t[#t + 1] = {"box", x0 + 0.8, x1 - 0.8, y0 + 0.8, y1 - 0.8, 4.2, 4.8, "solar"}
    if along == "x" then
      for k = 1, 3 do t[#t + 1] = {"box", x0 + k * 3 - 0.3, x0 + k * 3 + 0.3, y0 + 0.8, y1 - 0.8, 4.6, 4.9, "solargrid"} end
      t[#t + 1] = {"box", x0 + 0.8, x1 - 0.8, (y0 + y1) / 2 - 0.3, (y0 + y1) / 2 + 0.3, 4.6, 4.9, "solargrid"}
    else
      for k = 1, 3 do t[#t + 1] = {"box", x0 + 0.8, x1 - 0.8, y0 + k * 3 - 0.3, y0 + k * 3 + 0.3, 4.6, 4.9, "solargrid"} end
      t[#t + 1] = {"box", (x0 + x1) / 2 - 0.3, (x0 + x1) / 2 + 0.3, y0 + 0.8, y1 - 0.8, 4.6, 4.9, "solargrid"}
    end
  end
end

local model = {
  mode = "station", a = 5, b = 5, up = 40, frames = FRAMES, duration = 0.12, seams = true,
  -- Where damage strikes, in order (Design/StationStates.md): the battery block, the front row, the dome, the left module and the tall module at the back.
  breaches = {{68, 27, 12}, {37, 69, 8}, {46.7, 46.7, 17.2}, {13, 50, 12}, {19, 15, 22}},
  parts = function(frame)
    frame = frame or 1
    local pulse = PULSE[frame]
    -- A lamp lit for four frames of the eight, from frame `from`.
    local function lamp(from) return ((frame - from) % FRAMES < 4) and "redlamp" or "grille" end
    local t = {}
    local function add(p) t[#t + 1] = p end
    -- The reactor: a base ring, the glass dome, a two-tier cap and a box on top with a blue screen.
    local CX, CY = 38, 38
    add({"cylz", CX, CY, 18.5, 0, 6, "station"})
    add({"sphere", CX, CY, 5, 17.5, "glass", zmin = 5, pulse = pulse})
    add({"cylz", CX, CY, 11.5, 19, 22, "station"})
    add({"cylz", CX, CY, 7.5, 22, 24, "station"})
    add({"rbox", CX - 5, CX + 5, CY - 5, CY + 5, 23.5, 29.5, 1, "station"})
    add({"box", CX - 3, CX + 3, CY - 3, CY + 3, 29.3, 29.8, "solar"})
    vent(t, "y", CY + 5.1, CX - 3.5, CX + 3.5, 24.5, 28.5)
    vent(t, "x", CX + 5.1, CY - 3.5, CY + 3.5, 24.5, 28.5)
    -- Segments around the cap and the base ring: dark notches, and vents on the base's front.
    for _, deg in ipairs({0, 30, 60, 90}) do
      local c, s = math.cos(math.rad(deg)), math.sin(math.rad(deg))
      add({"box", CX + 11.5 * c - 0.5, CX + 11.5 * c + 0.5, CY + 11.5 * s - 0.5, CY + 11.5 * s + 0.5, 19, 22, "grille"})
    end
    for _, deg in ipairs({15, 45, 75}) do
      local c, s = math.cos(math.rad(deg)), math.sin(math.rad(deg))
      local x, y = CX + 18.1 * c, CY + 18.1 * s
      add({"box", x - 1.6, x + 1.6, y - 1.6, y + 1.6, 1.5, 5, "hot"})
      add({"box", x - 1.2, x + 1.9, y - 1.2, y + 1.9, 2.8, 3.6, "amber"})
    end
    -- The back: a tall module with a grilled roof, and a lower one carrying the main mast.
    add({"rbox", 10, 28, 8, 22, 0, 22, R, "station"}); grille(t, 13, 25, 11, 19, 22, 3)
    vent(t, "y", 22, 13, 25, 12, 18)
    add({"rbox", 28, 44, 6, 18, 0, 17, R, "station"})
    add({"rod", 40, 12, 17, 40, 12, 38, 0.7, "dark"}); add({"cylz", 40, 12, 1.4, 17, 23, "yellow"})
    add({"sphere", 40, 12, 38.6, 1.3, lamp(1)})
    add({"rod", 35, 13, 17, 35, 13, 31, 0.5, "dark"}); add({"sphere", 35, 13, 31.5, 1, lamp(3)})
    -- The left: a module with a vent and an amber stripe on its roof edge.
    add({"rbox", 6, 20, 22, 50, 0, 19, R, "station"})
    vent(t, "y", 50, 9, 17, 9, 15)
    add({"box", 7, 19, 22, 25, 18.8, 19.4, "yellow"}); grille(t, 9, 17, 29, 45, 19, 4)
    -- The front-left row: three modules with grilled roofs, vents and cyan lights at their feet.
    -- A running light goes along their cyan lights and round the corner, one light every two frames.
    local function run(i) return (frame + 1) // 2 == i and "white" or "glint" end
    for i, x0 in ipairs({14, 30, 46}) do
      add({"rbox", x0, x0 + 14, 57, 69, 0, 12, R, "station"})
      grille(t, x0 + 3, x0 + 11, 59.5, 65.5, 12, 2)
      vent(t, "y", 69, x0 + 3, x0 + 11, 5, 10)
      add({"box", x0 + 3, x0 + 11, 68.7, 69.5, 1.2, 2.4, run(i)})
    end
    add({"box", 59.7, 60.5, 60, 67, 1.2, 2.4, run(4)})
    -- A hazard-striped ramp beside the dome.
    add({"rbox", 14, 24, 50, 57, 0, 5, 0.8, "station"})
    for i = 0, 2 do add({"box", 15.5 + i * 2.8, 16.9 + i * 2.8, 51, 56, 4.9, 5.3, "yellow"}) end
    -- The right: the battery block with a lightning panel, and a block with a yellow-framed door.
    add({"rbox", 54, 68, 18, 36, 0, 16, R, "station"})
    add({"box", 67.6, 68.5, 20.5, 33.5, 2, 14, "yellow"})
    add({"box", 67.9, 68.7, 21.5, 32.5, 3, 13, "black"})
    local bolt = pulse >= 1 and "white" or "yellow"
    add({"box", 68.2, 69, 27, 29, 8.5, 12, bolt})
    add({"box", 68.2, 69, 25, 29, 7.4, 8.6, bolt})
    add({"box", 68.2, 69, 25, 27, 4, 8, bolt})
    grille(t, 57, 65, 21, 30, 16, 3)
    add({"rbox", 54, 66, 40, 54, 0, 12, R, "station"})
    add({"box", 65.6, 66.5, 43, 51, 1.5, 10, "yellow"})
    add({"box", 65.9, 66.7, 44, 50, 2.5, 9, "black"})
    -- The back right: a sensor sphere on a post, and a second mast.
    add({"rbox", 48, 56, 8, 16, 0, 8, 1, "station"})
    add({"rod", 52, 12, 8, 52, 12, 21, 0.8, "dark"}); add({"sphere", 52, 12, 23.5, 3.4, "dish"})
    add({"rbox", 58, 63, 10, 16, 0, 10, 1, "station"})
    add({"rod", 60.5, 13, 10, 60.5, 13, 28, 0.5, "dark"}); add({"sphere", 60.5, 13, 28.6, 1.1, lamp(5)})
    -- Solar arrays along the two front edges, on truss arms from the modules.
    array(t, "x", 0, 71.5); array(t, "x", 28, 71.5)
    array(t, "y", 0, 71.5); array(t, "y", 28, 71.5)
    add({"box", 18, 21, 68, 71, 2.5, 3.6, "dark"}); add({"box", 40, 43, 68, 71, 2.5, 3.6, "dark"})
    add({"box", 68, 71, 18, 21, 2.5, 3.6, "dark"}); add({"box", 66, 71, 40, 43, 2.5, 3.6, "dark"})
    return t
  end,
}
return model
