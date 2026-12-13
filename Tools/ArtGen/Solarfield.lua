-- Orbital-Solarfield, redrawn after the starbase mockup: a hub module with four solar wings, blue cells on amber
-- frames, a beacon mast, and a glint sweeping across the cells over six frames. A floating 1x1 station.
-- params: out.
local HERE = debug.getinfo(1, "S").source:match("^@(.*[/\\])") or ""
local iso = dofile(HERE .. "Iso.lua")
local hex = iso.hex
local W, H, OX, OY = 64, 64, 32, 18
local spr, layers = iso.sprite(W, H, {"Station"})

local FRAME = {top = hex("#de9e41"), left = hex("#be772b"), right = hex("#884b2b"), edge = hex("#e8c170"), base = hex("#602c2c")}
local HUB = {top = hex("#a8b5b2"), left = hex("#819796"), right = hex("#577277"), edge = hex("#c7cfcc"), base = hex("#394a50"), corner = hex("#a8b5b2")}
local CELL, CELL_LINE, CELL_LIT, GLINT = hex("#3c5e8b"), hex("#253a5e"), hex("#4f8fba"), hex("#a4dddb")

local WINGS = {               -- X0, X1, Y0, Y1, drawn back to front
  back = {{-3, 11, 13, 19}, {13, 19, -3, 11}},
  front = {{21, 35, 13, 19}, {13, 19, 21, 35}},
}

local FRAMES = 6
for f = 1, FRAMES do
  if f > 1 then spr:newFrame() end
  local img = Image(W, H, ColorMode.RGB)
  local c = iso.new(img, OX, OY)
  local sweep = -8 + (f - 1) * 10          -- where the glint crosses, in X + Y
  local function wing(w)
    iso.box(c, w[1], w[2], w[3], w[4], 5, 6, FRAME)
    iso.topRect(c, w[1] + 1, w[2] - 1, w[3] + 1, w[4] - 1, 6, nil, function(x, y)
      local wx, wy = x + w[1] + 1, y + w[3] + 1
      if math.abs((wx + wy) - (sweep + 16)) < 1.5 then return GLINT end
      if math.floor(x) % 4 == 3 or math.floor(y) % 3 == 2 then return CELL_LINE end
      return ((math.floor(x) + math.floor(y)) % 5 == 0) and CELL_LIT or CELL
    end)
  end
  for _, w in ipairs(WINGS.back) do wing(w) end
  iso.box(c, 11, 21, 11, 21, 0, 13, HUB)
  iso.faceRect(c, "left", 21, 12, 20, 8.5, 10, nil, function(u) if u % 3 < 1.8 then return hex("#e8c170") end end)
  iso.faceRect(c, "right", 21, 12, 20, 8.5, 10, nil, function(u) if u % 3 < 1.8 then return hex("#de9e41") end end)
  for _, w in ipairs(WINGS.front) do wing(w) end
  iso.box(c, 15, 17, 15, 17, 13, 19, HUB)  -- mast
  local tx, ty = OX + 0, math.floor(OY + 16 - 19) - 1
  img:drawPixel(tx, ty, hex("#cf573c"))
  img:drawPixel(tx - 1, ty, hex("#a53030")); img:drawPixel(tx + 1, ty, hex("#a53030")); img:drawPixel(tx, ty - 1, hex("#a53030"))
  spr:newCel(layers["Station"], f, img, Point(0, 0))
  local fill = Image(W, H, ColorMode.RGB); fill:clear(hex("#090a14"))
  spr:newCel(spr.layers[1], f, fill, Point(0, 0))
  spr.frames[f].duration = f == 1 and 1.2 or 0.12
end

local lowest, minX, maxX = 0, W, 0
for f = 1, FRAMES do
  local c = layers["Station"]:cel(f)
  for p in c.image:pixels() do
    if app.pixelColor.rgbaA(p()) > 0 then lowest = math.max(lowest, p.y); minX = math.min(minX, p.x); maxX = math.max(maxX, p.x) end
  end
end
local mid = (minX + maxX + 1) // 2
local s = spr:newSlice(Rectangle(mid - 16, lowest - 15, 32, 16))
s.name = "Footprint_1x1"
spr:saveAs(app.params["out"])
print("saved; drawn", minX, maxX, "lowest", lowest)
