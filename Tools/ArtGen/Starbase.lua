-- Orbital-Starbase: the large HQ from the sample screen, a 6x6 station with hangar doors, amber windows and an
-- emblem. Draws the building and the footprint; Deck.lua adds the deck and Accents.lua the beacons.
-- params: out.
local HERE = debug.getinfo(1, "S").source:match("^@(.*[/\\])") or ""
local iso = dofile(HERE .. "Iso.lua")
local hex = iso.hex
local W, H, OX, OY = 192, 152, 96, 44
local spr, layers = iso.sprite(W, H, {"Building"})
local img = Image(W, H, ColorMode.RGB)
local c = iso.new(img, OX, OY)

local PLINTH = {top = hex("#555555"), left = hex("#555555"), right = hex("#000055"), edge = hex("#555555"), base = hex("#000000")}
local BODY = {top = hex("#55aaaa"), left = hex("#555555"), right = hex("#555555"), edge = hex("#aaaaaa"), base = hex("#000055"), corner = hex("#55aaaa")}
local UPPER = {top = hex("#aaaaaa"), left = hex("#55aaaa"), right = hex("#555555"), edge = hex("#aaffff"), base = hex("#555555"), corner = hex("#aaaaaa")}
local SEAM_L, SEAM_R, DARK = hex("#555555"), hex("#000055"), hex("#000000")
local AMBER_LIT, AMBER, AMBER_DARK = hex("#ffaa55"), hex("#ffaa00"), hex("#ff5500")

local function windows(face, plane, u0, u1, z0, z1, lit)
  iso.faceRect(c, face, plane, u0, u1, z0, z1, nil, function(u, z)
    if u % 6 < 4 then
      if lit then return z > (z1 - z0) / 2 and AMBER_LIT or AMBER end
      return z > (z1 - z0) / 2 and AMBER or AMBER_DARK
    end
  end)
end
local function seams(face, plane, u0, u1, z0, z1, every, colr)
  for u = u0 + every, u1 - 1, every do iso.faceRect(c, face, plane, u, u + 0.9, z0 + 1, z1 - 0.5, colr) end
end

-- Back to front.
iso.box(c, 6, 90, 6, 90, 0, 4, PLINTH)
iso.box(c, 14, 56, 10, 44, 4, 38, BODY)                 -- back block
seams("left", 44, 14, 56, 4, 38, 14, SEAM_L)
windows("left", 44, 16, 54, 31, 35, true)
iso.box(c, 26, 54, 14, 40, 38, 54, UPPER)               -- upper block
windows("left", 40, 28, 52, 44, 48, true)
windows("right", 54, 16, 38, 44, 48, false)
iso.topRect(c, 30, 46, 18, 30, 54, nil, function(x, y) if x % 3 < 1 then return SEAM_L end end)
iso.box(c, 10, 56, 44, 84, 4, 28, BODY)                 -- hangar block
-- Two hangar doors, glowing from inside, slatted.
for _, d in ipairs({{14, 30}, {34, 50}}) do
  iso.faceRect(c, "left", 84, d[1] - 1, d[2] + 1, 4, 21, DARK)
  iso.faceRect(c, "left", 84, d[1], d[2], 4.5, 19.5, nil, function(u, z)
    if z < 3 then return AMBER_LIT end
    return (math.floor(z) % 3 == 0) and AMBER_DARK or AMBER
  end)
end
iso.faceRect(c, "left", 84, 10.5, 55.5, 23, 24, SEAM_L)  -- a band above the doors
windows("left", 84, 14, 52, 25, 27, true)
iso.box(c, 16, 32, 56, 72, 28, 33, UPPER)               -- roof unit
iso.box(c, 38, 48, 60, 70, 28, 31, UPPER)
iso.box(c, 56, 86, 28, 84, 4, 46, BODY)                 -- tall block
seams("left", 84, 56, 86, 4, 46, 10, SEAM_L)
windows("left", 84, 60, 82, 34, 38, true)
windows("left", 84, 60, 82, 12, 15, true)
seams("right", 86, 28, 84, 4, 46, 14, SEAM_R)
windows("right", 86, 30, 82, 8, 11, false)
-- Emblem on the right face: a chevron on a dark plate.
iso.faceRect(c, "right", 86, 45, 67, 18, 40, SEAM_R)
iso.faceLine(c, "right", 86, 49, 36, 56, 23, 1.5, hex("#55aaff"))
iso.faceLine(c, "right", 86, 56, 23, 63, 36, 1.5, hex("#55aaff"))
iso.faceLine(c, "right", 86, 56, 36, 56, 29, 0.9, hex("#55ffff"))
iso.box(c, 62, 78, 34, 50, 46, 51, UPPER)               -- vent on the tall block
iso.topRect(c, 64, 76, 36, 48, 51, nil, function(x, y) if math.floor(y) % 3 == 0 then return SEAM_L end end)
iso.box(c, 66, 72, 60, 66, 46, 56, UPPER)               -- mast base
iso.box(c, 68, 70, 62, 64, 56, 66, {top = hex("#aaffff"), left = hex("#aaaaaa"), right = hex("#55aaaa"), edge = hex("#ffffff"), base = hex("#555555")})

spr:newCel(layers["Building"], 1, img, Point(0, 0))
local s = spr:newSlice(Rectangle(0, OY, W, 96))
s.name = "Footprint_6x6"
spr:saveAs(app.params["out"])
print("saved", app.params["out"])
