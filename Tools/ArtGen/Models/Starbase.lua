-- Starbase, for RenderModels.lua. Station models are in world coordinates from the footprint's top corner
-- (X down-right, Y down-left, Z up), in world units, 16 to a tile.
-- The HQ after the owner's picture: a ring station with no deck. A hub with a stepped tower, amber windows, the cyan
-- V emblem and antenna masts with red lamps; four arms out across a segmented ring lit with amber, ending in two
-- glowing hangars at the front, a green geodesic dome on the left and a radar dish at the back. Twin tanks sit on the
-- ring and a solar array stands on a mast behind the hub.
-- Sixteen frames loop: the dish turns a full circle, lights chase round the ring, the hangar doors glow brighter in
-- two pulses and the masts' red lamps blink out of step.
local FRAMES = 16
local C = 48
local R = 1.2

-- A small box centred at angle deg on a circle of radius rad round the hub.
local function onCircle(t, deg, rad, half, z0, z1, mat)
  local x, y = C + rad * math.cos(math.rad(deg)), C + rad * math.sin(math.rad(deg))
  t[#t + 1] = {"box", x - half, x + half, y - half, y + half, z0, z1, mat}
end

-- A hangar at the end of an arm: a block with a glowing door on its outer face, along +X ("x") or +Y ("y").
local function hangar(t, along, door)
  if along == "x" then
    t[#t + 1] = {"rbox", 78, 94, 39, 57, 3, 16, R, "station"}
    t[#t + 1] = {"box", 93.4, 94.4, 41.5, 54.5, 4.5, 13.5, "dark"}
    t[#t + 1] = {"box", 93.8, 94.7, 42.5, 53.5, 5.5, 12.5, door, wake = 0.92}
    for _, z in ipairs({7.5, 10}) do t[#t + 1] = {"box", 94.2, 94.9, 42.5, 53.5, z, z + 0.7, "hot", wake = 0.92} end
    t[#t + 1] = {"box", 80, 92, 56.6, 57.4, 10, 12, "amber"}
  else
    t[#t + 1] = {"rbox", 39, 57, 78, 94, 3, 16, R, "station"}
    t[#t + 1] = {"box", 41.5, 54.5, 93.4, 94.4, 4.5, 13.5, "dark"}
    t[#t + 1] = {"box", 42.5, 53.5, 93.8, 94.7, 5.5, 12.5, door, wake = 0.92}
    for _, z in ipairs({7.5, 10}) do t[#t + 1] = {"box", 42.5, 53.5, 94.2, 94.9, z, z + 0.7, "hot", wake = 0.92} end
    t[#t + 1] = {"box", 56.6, 57.4, 80, 92, 10, 12, "amber"}
  end
end

local model = {
  mode = "station", a = 6, b = 6, up = 58, frames = FRAMES, duration = 0.12, seams = true,
  -- The states (Design/StationStates.md): where damage strikes, in order, on the front-right hangar, the ring's front,
  -- the tower, the left hangar and the ring's back. Dark keeps the main mast's lamp blinking slowly: the Steward is
  -- awake. PowerUp lights the lamps, then the windows from the bottom up, then the hangar doors, over about two seconds.
  breaches = {{86, 48, 16}, {67.4, 67.4, 13}, {55, 45, 28}, {48, 86, 16}, {22.2, 38.6, 13}},
  darkFrames = {1.0, 1.0},
  powerUp = {frames = 12, duration = 0.16},
  parts = function(frame)
    frame = frame or 1
    local t = {}
    local function add(p) t[#t + 1] = p end
    -- A lamp lit for four frames of each eight, from frame `from`.
    local function lamp(from) return ((frame - from) % 8 < 4) and "redlamp" or "grille" end
    -- The doors are brighter for three frames of each eight.
    local door = ((frame - 1) % 8 >= 3 and (frame - 1) % 8 <= 5) and "yellow" or "amber"

    -- The ring, its groove, its segment seams and its amber lights.
    add({"ringz", C, C, 24, 31, 8, 13, "station"})
    add({"ringz", C, C, 27, 28, 12.9, 13.3, "grille"})
    for deg = 0, 345, 30 do onCircle(t, deg + 15, 27.5, 0.6, 12.9, 13.4, "grille") end
    -- Every fourth light is lit cyan, and the lit ones move on a light every frame, round from the back to the front.
    for i, deg in ipairs((function() local l = {} for d = -60, 150, 10 do l[#l + 1] = d end return l end)()) do
      onCircle(t, deg, 31, 0.7, 10, 11.4, (i - frame) % 4 == 0 and "glint" or "amber")
    end
    for deg = -60, 150, 20 do onCircle(t, deg + 5, 31, 0.6, 8.2, 8.9, "glint") end

    -- Four arms, from the hub across the ring, with amber windows along the sides that face the viewer.
    add({"rbox", 48, 79, 44, 52, 7, 12.5, R, "station"})
    add({"rbox", 44, 52, 48, 79, 7, 12.5, R, "station"})
    add({"rbox", 17, 48, 44, 52, 7, 12.5, R, "station"})
    add({"rbox", 44, 52, 16, 48, 7, 12.5, R, "station"})
    for x = 63, 75, 4 do add({"box", x, x + 2, 51.6, 52.4, 9, 10.5, "amber"}) end
    for y = 63, 75, 4 do add({"box", 51.6, 52.4, y, y + 2, 9, 10.5, "amber"}) end
    for x = 20, 40, 5 do add({"box", x, x + 2, 51.6, 52.4, 9, 10.5, "amber"}) end
    for y = 19, 40, 5 do add({"box", 51.6, 52.4, y, y + 2, 9, 10.5, "amber"}) end

    -- The two hangars at the front.
    hangar(t, "x", door)
    hangar(t, "y", door)

    -- The green geodesic dome on the left arm.
    add({"cylz", 12, 48, 11, 4, 10, "station"})
    add({"sphere", 12, 48, 9, 10, "dome", zmin = 9})
    for deg = 0, 120, 30 do
      local x, y = 12 + 11 * math.cos(math.rad(deg)), 48 + 11 * math.sin(math.rad(deg))
      add({"box", x - 0.7, x + 0.7, y - 0.7, y + 0.7, 6, 7.4, "amber"})
    end

    -- The radar module on the back arm.
    add({"rbox", 41, 55, 4, 18, 5, 16, R, "station"})
    add({"box", 54.6, 55.4, 7, 15, 10, 12, "amber"})
    add({"rod", 48, 11, 16, 48, 11, 22, 0.8, "dark"})
    -- The dish leans 36 degrees from upright and turns a full circle about the vertical in the loop.
    local turn = math.rad(121 - (frame - 1) * 360 / FRAMES)
    local ax = {0.583 * math.cos(turn), 0.583 * math.sin(turn), 0.81}
    add({"dish", {48, 11, 22}, ax, 8.5, 3, "dish"})
    add({"rod", 48, 11, 22, 48 + 7.4 * ax[1], 11 + 7.4 * ax[2], 22 + 7.4 * ax[3], 0.35, "dark"})

    -- Twin tanks on the ring at the right.
    for _, deg in ipairs({-54, -38}) do
      local x, y = C + 30 * math.cos(math.rad(deg)), C + 30 * math.sin(math.rad(deg))
      add({"cylz", x, y, 4, 6, 17, "station"})
      add({"ringz", x, y, 3.2, 4.1, 11, 12, "amber"})
      add({"sphere", x, y, 17, 4, "dish", zmin = 17})
    end

    -- The solar array on its mast, on the ring at the back left.
    local SX, SY = 21, 40
    add({"rod", SX, SY, 13, SX, SY, 30, 0.7, "dark"})
    for _, w in ipairs({{-11, -0.6}, {0.6, 11}}) do
      for _, v in ipairs({{-7, -0.6}, {0.6, 7}}) do
        local x0, x1, y0, y1 = SX + w[1], SX + w[2], SY + v[1], SY + v[2]
        add({"box", x0, x1, y0, y1, 29.6, 30.4, "dark"})
        add({"box", x0 + 0.7, x1 - 0.7, y0 + 0.7, y1 - 0.7, 30.2, 30.8, "solar"})
        for k = 1, 3 do add({"box", x0 + k * 3 - 0.25, x0 + k * 3 + 0.25, y0 + 0.7, y1 - 0.7, 30.6, 30.9, "solargrid"}) end
      end
    end

    -- The hub: a base drum with amber windows, a narrower drum, the tower block with the emblem, and a crown of masts.
    add({"cylz", C, C, 14, 4, 14, "station"})
    for deg = -50, 140, 15 do onCircle(t, deg, 14, 0.8, 9, 11, "amber") end
    add({"cylz", C, C, 10, 14, 21, "station"})
    for deg = -40, 130, 20 do onCircle(t, deg, 10, 0.7, 16.5, 18.5, "amber") end
    add({"rbox", C - 7, C + 7, C - 7, C + 7, 20, 33, R, "station"})
    for z = 23, 30, 3.5 do add({"box", C - 6, C - 2, C + 6.6, C + 7.4, z, z + 1.4, "amber"}) end
    add({"box", C + 6.6, C + 7.5, C - 5, C + 5, 22, 32, "black"})
    -- The V, placed so it is symmetric on screen: on this face a step along +Y moves left and down by half a pixel.
    for i = 0, 6 do
      local off = 3.6 - i * 0.6
      local h = 24.5 + off * 1.5
      add({"box", C + 7.1, C + 7.9, C + off - 0.55, C + off + 0.55, h + off / 2 - 0.7, h + off / 2 + 0.7, "glint"})
      add({"box", C + 7.1, C + 7.9, C - off - 0.55, C - off + 0.55, h - off / 2 - 0.7, h - off / 2 + 0.7, "glint"})
    end
    add({"cylz", C, C, 5, 33, 37, "station"})
    add({"rbox", C - 3, C + 3, C - 3, C + 3, 37, 40, 0.8, "station"})
    add({"rod", C, C, 40, C, C, 56, 0.6, "dark"}); add({"sphere", C, C, 56.6, 1.2, lamp(1), darkBlink = true})
    add({"rod", C - 4, C + 3, 33, C - 4, C + 3, 47, 0.45, "dark"}); add({"sphere", C - 4, C + 3, 47.5, 1, lamp(3)})
    add({"rod", C + 3, C - 4, 33, C + 3, C - 4, 45, 0.45, "dark"}); add({"sphere", C + 3, C - 4, 45.5, 1, lamp(5)})
    return t
  end,
}
return model
