-- Orbital-MiningRig: an asteroid being mined, from the sample screen. A molten dig site that pulses over four
-- frames, two rig modules on struts with amber windows and a beacon. A floating 2x2 station.
-- params: out.
local HERE = debug.getinfo(1, "S").source:match("^@(.*[/\\])") or ""
local iso = dofile(HERE .. "Iso.lua")
local rock = dofile(HERE .. "Rock.lua")
local hex = iso.hex
local W, H = 80, 76
local spr, layers = iso.sprite(W, H, {"Rock", "Rig"})

local MODULE = {top = hex("#aaaaaa"), left = hex("#55aaaa"), right = hex("#555555"), edge = hex("#aaffff"), base = hex("#555555"), corner = hex("#aaaaaa")}
local STRUT, STRUT_DARK, ARM = hex("#555555"), hex("#000055"), hex("#55aaaa")
local AMBER_LIT, AMBER = hex("#ffaa55"), hex("#ffaa00")

local function line(img, x0, y0, x1, y1, colr, shade)
  local n = math.max(math.abs(x1 - x0), math.abs(y1 - y0))
  for i = 0, n do
    local x = math.floor(x0 + (x1 - x0) * i / n + 0.5)
    local y = math.floor(y0 + (y1 - y0) * i / n + 0.5)
    if shade then img:drawPixel(x + 1, y, shade) end
    img:drawPixel(x, y, colr)
  end
end

-- The rig, the same in every frame.
local rig = Image(W, H, ColorMode.RGB)
line(rig, 56, 40, 50, 49, STRUT, STRUT_DARK)            -- struts down to the rock
line(rig, 64, 41, 54, 53, STRUT, STRUT_DARK)
line(rig, 52, 34, 44, 40, ARM, STRUT_DARK)              -- the drill arm into the dig site
line(rig, 44, 40, 42, 43, hex("#aaffff"))
line(rig, 30, 22, 30, 28, STRUT, STRUT_DARK)            -- the small module's leg
local m1 = iso.new(rig, 60, 30)
iso.box(m1, 0, 12, 0, 10, 0, 9, MODULE)
iso.faceRect(m1, "left", 10, 1, 11, 4, 6.5, nil, function(u, z) if u % 4 < 2.5 then return z > 1.2 and AMBER_LIT or AMBER end end)
iso.faceRect(m1, "right", 12, 1, 9, 4, 6.5, nil, function(u, z) if u % 4 < 2.5 then return AMBER end end)
local m2 = iso.new(rig, 30, 16)
iso.box(m2, 0, 7, 0, 7, 0, 6, MODULE)
iso.faceRect(m2, "left", 7, 1, 6, 2.5, 4.5, AMBER)
-- A beacon mast on the large module.
local bx, by = 60, 21
rig:drawPixel(bx, by, hex("#000055"))
for i = 1, 6 do rig:drawPixel(bx, by - i, hex("#555555")) end
rig:drawPixel(bx, by - 7, hex("#ff5555"))
rig:drawPixel(bx - 1, by - 7, hex("#ff0000")); rig:drawPixel(bx + 1, by - 7, hex("#ff0000")); rig:drawPixel(bx, by - 8, hex("#ff0000"))

-- Four frames of rock, the dig site's glow breathing in and out.
local radii = {0.30, 0.35, 0.40, 0.35}
for f = 1, #radii do
  if f > 1 then spr:newFrame() end
  local img = Image(W, H, ColorMode.RGB)
  rock.asteroid(img, 34, 46, 24, 7311, {craters = 4, squash = 0.86, hot = {0.42, -0.12, radii[f]}})
  spr:newCel(layers["Rock"], f, img, Point(0, 0))
  spr:newCel(layers["Rig"], f, rig, Point(0, 0))
  spr.frames[f].duration = 0.15
  local fill = Image(W, H, ColorMode.RGB); fill:clear(hex("#000000"))
  spr:newCel(spr.layers[1], f, fill, Point(0, 0))
end

-- Floating station: the footprint's diamond under its middle, bottom corner on the lowest pixel.
local lowest, minX, maxX = 0, W, 0
for f = 1, #radii do
  for _, l in ipairs({layers["Rock"], layers["Rig"]}) do
    local c = l:cel(f)
    for p in c.image:pixels() do
      if app.pixelColor.rgbaA(p()) > 0 then
        local y = p.y + c.position.y
        if y > lowest then lowest = y end
        minX = math.min(minX, p.x + c.position.x); maxX = math.max(maxX, p.x + c.position.x)
      end
    end
  end
end
local mid = math.floor((minX + maxX + 1) / 2)
local s = spr:newSlice(Rectangle(mid - 32, lowest - 31, 64, 32))
s.name = "Footprint_2x2"
spr:saveAs(app.params["out"])
print("saved; drawn x", minX, maxX, "lowest", lowest, "footprint at", mid - 32, lowest - 31)
