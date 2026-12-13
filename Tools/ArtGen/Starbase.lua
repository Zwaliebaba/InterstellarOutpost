-- Orbital-Starbase: the large HQ from the starbase mockup, a 6x6 station with hangar doors, amber windows and an
-- emblem. Draws the building and the footprint; Deck.lua adds the deck and Accents.lua the beacons.
-- params: out.
local HERE = debug.getinfo(1, "S").source:match("^@(.*[/\\])") or ""
local iso = dofile(HERE .. "Iso.lua")
local hex = iso.hex
local W, H, OX, OY = 192, 152, 96, 44
local spr, layers = iso.sprite(W, H, {"Building"})
local img = Image(W, H, ColorMode.RGB)
local c = iso.new(img, OX, OY)

local PLINTH = {top = hex("#394a50"), left = hex("#394a50"), right = hex("#202e37"), edge = hex("#577277"), base = hex("#151d28")}
local BODY = {top = hex("#819796"), left = hex("#577277"), right = hex("#394a50"), edge = hex("#a8b5b2"), base = hex("#202e37"), corner = hex("#819796")}
local UPPER = {top = hex("#a8b5b2"), left = hex("#819796"), right = hex("#577277"), edge = hex("#c7cfcc"), base = hex("#394a50"), corner = hex("#a8b5b2")}
local SEAM_L, SEAM_R, DARK = hex("#394a50"), hex("#202e37"), hex("#151d28")
local AMBER_LIT, AMBER, AMBER_DARK = hex("#e8c170"), hex("#de9e41"), hex("#be772b")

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
iso.faceLine(c, "right", 86, 49, 36, 56, 23, 1.5, hex("#73bed3"))
iso.faceLine(c, "right", 86, 56, 23, 63, 36, 1.5, hex("#73bed3"))
iso.faceLine(c, "right", 86, 56, 36, 56, 29, 0.9, hex("#a4dddb"))
iso.box(c, 62, 78, 34, 50, 46, 51, UPPER)               -- vent on the tall block
iso.topRect(c, 64, 76, 36, 48, 51, nil, function(x, y) if math.floor(y) % 3 == 0 then return SEAM_L end end)
iso.box(c, 66, 72, 60, 66, 46, 56, UPPER)               -- mast base
iso.box(c, 68, 70, 62, 64, 56, 66, {top = hex("#c7cfcc"), left = hex("#a8b5b2"), right = hex("#819796"), edge = hex("#ebede9"), base = hex("#577277")})

spr:newCel(layers["Building"], 1, img, Point(0, 0))
local s = spr:newSlice(Rectangle(0, OY, W, 96))
s.name = "Footprint_6x6"
spr:saveAs(app.params["out"])
print("saved", app.params["out"])
