-- Effect-StationDamage: a hull breach for stations, larger than the ships' Effect-Damage, with the same two stages.
-- Light_Loop: sparks, a thin smoke trail and a blinking red warning light. Heavy_Loop: fire and a thick smoke column.
-- The breach is at (24, 56), marked by the 1 x 1 slice Breach; the game places it on a station's Breach_<n> slices.
-- small = "1" makes Effect-StationDamage-Small for 1 x 1 buildings (Design/StationStates.md §0, 8): half the size, its
-- breach at (12, 34). params: out, small.
local HERE = debug.getinfo(1, "S").source:match("^@(.*[/\\])") or ""
local iso = dofile(HERE .. "Iso.lua")
local hex = iso.hex
local SMALL = app.params["small"] == "1"
local S = SMALL and 0.5 or 1
local W, H, BX, BY, N = 48, 64, 24, 56, 12
if SMALL then W, H, BX, BY = 24, 38, 12, 34 end
local spr, layers = iso.sprite(W, H, {"Effect"})
local function hash(x, y, s)
  local n = (x * 374761393 + y * 668265263 + s * 2147483647) % 4294967296
  n = ((n ~ (n >> 13)) * 1274126177) % 4294967296
  return ((n ~ (n >> 16)) % 10000) / 10000
end
local SMOKE = {hex("#929292"), hex("#717171"), hex("#454545"), hex("#2d2d2d")}
local FIRE = {hex("#e3e3e3"), hex("#ffdf7d"), hex("#ffbe00"), hex("#ff0000"), hex("#aa0000")}

local function disc(img, x, y, r, col)
  for dy = -r, r do for dx = -r, r do
    if dx * dx + dy * dy <= r * r + r and x + dx >= 0 and x + dx < W and y + dy >= 0 and y + dy < H then img:drawPixel(x + dx, y + dy, col) end
  end end
end

-- Smoke puffs: K puffs evenly spaced in age, so the loop is seamless; each rises, drifts right and grows.
local function smoke(img, f, K, rise, rmax, seed)
  local puffs = {}
  for k = 0, K - 1 do
    local age = ((f - 1) / N + k / K) % 1
    puffs[#puffs + 1] = {age, k}
  end
  table.sort(puffs, function(p, q) return p[1] > q[1] end)   -- oldest (highest) first, young ones over them
  for _, p in ipairs(puffs) do
    local age, k = p[1], p[2]
    local x = BX + math.floor((age * 8 + math.sin(age * 6 + k) * 1.5) * S + 0.5)
    local y = BY - math.floor(3 * S) - math.floor(age * rise * S)
    local r = math.floor(1 + age * rmax * S + 0.5)
    local col = SMOKE[math.min(4, 1 + math.floor(age * 4))]
    disc(img, x, y, r, col)
    if r >= 2 then disc(img, x - 1, y - 1, r - 2, SMOKE[math.max(1, math.min(4, math.floor(age * 4)))]) end
  end
end

for f = 1, 2 * N do
  if f > 1 then spr:newFrame() end
  local img = Image(W, H, ColorMode.RGB)
  local heavy = f > N
  local lf = heavy and f - N or f
  if not heavy then
    smoke(img, lf, 4, 30, 3, 1)
    -- The breach: a dark gash with a glowing lip.
    for dx = -math.floor(2 * S), math.floor(2 * S) do img:drawPixel(BX + dx, BY, hex("#202020")) end
    img:drawPixel(BX - 1, BY - 1, hex("#ff0000")); img:drawPixel(BX + 1, BY - 1, (lf % 2 == 0) and hex("#ffbe00") or hex("#aa0000"))
    -- Sparks: a burst every six frames, flying out and cooling.
    for burst = 0, 1 do
      local t = (lf - 1 - burst * 6) % N
      if t < 4 then
        for k = 1, 6 do
          local ang = -math.pi * (0.1 + 0.8 * hash(k, burst, 3))
          local sp = (2 + hash(k, burst, 5) * 2.5) * S
          local x = BX + math.floor(math.cos(ang) * sp * (t + 1) + 0.5)
          local y = BY - 1 + math.floor(math.sin(ang) * sp * (t + 1) * 0.7 + 0.5)
          if x >= 0 and x < W and y >= 0 then img:drawPixel(x, y, FIRE[math.min(4, t + 1)]) end
        end
      end
    end
    -- A red warning light beside the breach, on for half the loop.
    local LX = BX + (SMALL and 4 or 6)
    if lf <= N / 2 then
      img:drawPixel(LX, BY - 2, hex("#ff0000"))
      if not SMALL then
        img:drawPixel(LX - 1, BY - 2, hex("#aa0000")); img:drawPixel(LX + 1, BY - 2, hex("#aa0000")); img:drawPixel(LX, BY - 3, hex("#aa0000"))
      end
    else
      img:drawPixel(LX, BY - 2, hex("#71001c"))
    end
  else
    smoke(img, lf, 6, 46, 6, 2)
    -- Fire: a flickering tongue of flame, hottest at the root.
    local w = SMALL and 3 or 5
    for dx = -w, w do
      local base = (1 - (math.abs(dx) / (w + 1)) ^ 1.5) ^ 1.4
      local tongue = (dx + lf) % 3 == 0 and 5 or 0
      local hgt = math.floor(base * (8 + tongue + 6 * hash(dx + 20, lf, 11)) * S + 0.5)
      local sway = math.floor((hash(dx, lf, 17) - 0.5) * 2 + 0.5)
      for i = 0, hgt - 1 do
        local rel = i / math.max(1, hgt)
        local c
        local x = BX + dx + ((rel > 0.6) and sway or 0)
        if rel < 0.3 and math.abs(dx) <= 1 and i >= 1 then c = FIRE[1]
        elseif rel < 0.45 then c = FIRE[2]
        elseif rel < 0.7 then c = FIRE[3]
        elseif rel < 0.9 then c = FIRE[4]
        else c = FIRE[5] end
        img:drawPixel(x, BY - i, c)
      end
    end
    -- Embers lifting off the fire.
    for k = 1, 4 do
      local age = ((lf - 1) / N + k / 4) % 1
      local x = BX + math.floor(((hash(k, 1, 13) - 0.5) * 12 + age * 4) * S)
      local y = BY - math.floor((10 + age * 20) * S)
      img:drawPixel(x, y, age < 0.5 and FIRE[2] or FIRE[4])
    end
    for dx = -math.floor(3 * S), math.floor(3 * S) do img:drawPixel(BX + dx, BY + 1, hex("#202020")) end
  end
  spr:newCel(layers["Effect"], f, img, Point(0, 0))
  local fill = Image(W, H, ColorMode.RGB); fill:clear(hex("#000000"))
  spr:newCel(spr.layers[1], f, fill, Point(0, 0))
  spr.frames[f].duration = 0.1
end
local t1 = spr:newTag(1, N); t1.name = "Light_Loop"
local t2 = spr:newTag(N + 1, 2 * N); t2.name = "Heavy_Loop"
local breach = spr:newSlice(Rectangle(BX, BY, 1, 1)); breach.name = "Breach"
spr:saveAs(app.params["out"])
print("saved")
