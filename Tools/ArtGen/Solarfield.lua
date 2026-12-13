-- Orbital-Solarfield, redrawn after the sample screen: a hub module with four solar wings, blue cells on amber
-- frames, a beacon mast, and a glint sweeping across the cells over six frames. A floating 1x1 station.
-- params: out.
local HERE = debug.getinfo(1, "S").source:match("^@(.*[/\\])") or ""
local iso = dofile(HERE .. "Iso.lua")
local hex = iso.hex
local W, H, OX, OY = 64, 64, 32, 18
local spr, layers = iso.sprite(W, H, {"Station"})

local FRAME = {top = hex("#ffbe00"), left = hex("#ff7d00"), right = hex("#715539"), edge = hex("#ffdf7d"), base = hex("#713939")}
local HUB = {top = hex("#b6b6b6"), left = hex("#929292"), right = hex("#717171"), edge = hex("#cacaca"), base = hex("#454545"), corner = hex("#b6b6b6")}
local CELL, CELL_LINE, CELL_LIT, GLINT = hex("#005571"), hex("#003971"), hex("#007dff"), hex("#7ddfff")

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
  iso.faceRect(c, "left", 21, 12, 20, 8.5, 10, nil, function(u) if u % 3 < 1.8 then return hex("#ffdf7d") end end)
  iso.faceRect(c, "right", 21, 12, 20, 8.5, 10, nil, function(u) if u % 3 < 1.8 then return hex("#ffbe00") end end)
  for _, w in ipairs(WINGS.front) do wing(w) end
  iso.box(c, 15, 17, 15, 17, 13, 19, HUB)  -- mast
  local tx, ty = OX + 0, math.floor(OY + 16 - 19) - 1
  img:drawPixel(tx, ty, hex("#ff0000"))
  img:drawPixel(tx - 1, ty, hex("#aa0000")); img:drawPixel(tx + 1, ty, hex("#aa0000")); img:drawPixel(tx, ty - 1, hex("#aa0000"))
  spr:newCel(layers["Station"], f, img, Point(0, 0))
  local fill = Image(W, H, ColorMode.RGB); fill:clear(hex("#000000"))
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
