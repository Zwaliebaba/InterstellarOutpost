-- UI-Selection: the selection bracket and the order marker (Design/MVP-Mining.md §5, ADR-029). One frame, each piece a
-- slice the game reads by name. Drawn in the sample screen's selection cyan, the colour it outlines the chosen tab and
-- fleet card with and brackets the minimap in, with white points. param: out.
local HERE = debug.getinfo(1, "S").source:match("^@(.*[/\\])") or ""
local iso = dofile(HERE .. "Iso.lua")
local hex = iso.hex
-- The sample screen's #a4dddb, #ebede9 and #73bed3 as VGA (Vga.lua): #7ddfff, #e3e3e3 and #00beff.
local INK = {w = hex("#7ddfff"), W = hex("#e3e3e3"), c = hex("#00beff")}
local W, H = 24, 9

-- Name, top-left on the canvas, rows, and the nine-patch centre (x, y, w, h within the slice) or nil.
local PIECES = {
  -- Four corners round a clear middle. The centre is the middle pixel: the game draws each corner at its corner of the
  -- selected ship's opaque bounds, a pixel clear of them, and nothing between.
  {"SelectionBracket", 0, 0, {
    "Wwww.wwwW",
    "w.......w",
    "w.......w",
    "w.......w",
    ".........",
    "w.......w",
    "w.......w",
    "w.......w",
    "Wwww.wwwW",
  }, {4, 4, 1, 1}},
  -- A ring on the ground's diamond, 2:1 like a tile, centred on the rock or the point an order was given at.
  {"OrderMarker", 10, 0, {
    "......W......",
    "....ww.ww....",
    "..wc.....cw..",
    "Wc.........cW",
    "..wc.....cw..",
    "....ww.ww....",
    "......W......",
  }, nil},
}

local spr, layers = iso.sprite(W, H, {"Selection"})
local img = Image(W, H, ColorMode.RGB)
for _, piece in ipairs(PIECES) do
  local name, x0, y0, rows, center = piece[1], piece[2], piece[3], piece[4], piece[5]
  for y, row in ipairs(rows) do for x = 1, #row do
    local ink = INK[row:sub(x, x)]
    if ink then img:drawPixel(x0 + x - 1, y0 + y - 1, ink) end
  end end
  local slice = spr:newSlice(Rectangle(x0, y0, #rows[1], #rows))
  slice.name = name
  if center then slice.center = Rectangle(center[1], center[2], center[3], center[4]) end
end
spr:newCel(layers["Selection"], 1, img, Point(0, 0))
spr:saveAs(app.params["out"])
print("saved")
