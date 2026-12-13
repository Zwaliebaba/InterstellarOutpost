-- Puts a station on a floating metal deck the size of its footprint, in the style of the sample screen:
-- slate plating with tile seams, a lit front lip, dark sides with amber running lights, amber dots on the back rim.
-- params: src, out, a, b (footprint tiles), x0, y0 (footprint rect), T (deck depth px),
--         delete (ground layers to remove), clip (layers clipped to the deck top), cliponly (colour to clip, or "all"),
--         recolor ("#rrggbb>#rrggbb,..." applied to clipped layers)
local P = app.params
local spr = Sprite{ fromFile = P["src"] }
app.activeSprite = spr
local rgb = app.pixelColor.rgba
local function hex(s) return rgb(tonumber(s:sub(2, 3), 16), tonumber(s:sub(4, 5), 16), tonumber(s:sub(6, 7), 16), 255) end
local a, b, x0, y0, T = tonumber(P["a"]), tonumber(P["b"]), tonumber(P["x0"]), tonumber(P["y0"]), tonumber(P["T"])
local w, h = 16 * (a + b), 8 * (a + b)
assert(x0 >= 0 and x0 + w <= spr.width, "deck does not fit across the canvas")

-- Apollo colours.
local TOP, SEAM = hex("#454545"), hex("#2d2d2d")
local RIM, LIP_LEFT, LIP_RIGHT = hex("#717171"), hex("#929292"), hex("#717171")
local SIDE_LEFT, SIDE_RIGHT, SIDE_LOW = hex("#2d2d2d"), hex("#202020"), hex("#141414")
local AMBER_LIT, AMBER_SHADE, AMBER_RIM = hex("#ffdf7d"), hex("#ffbe00"), hex("#ffbe00")

-- 1. Room below for the deck's sides, and a backdrop over the whole canvas.
local need = y0 + h + T
if need > spr.height then spr:crop(0, 0, spr.width, need) end
local W, H = spr.width, spr.height
local bg = spr.layers[1]
assert(bg.name == "BG")
for _, fr in ipairs(spr.frames) do
  local fill = Image(W, H, ColorMode.RGB); fill:clear(hex("#000000"))
  spr:newCel(bg, fr.frameNumber, fill, Point(0, 0))
end

-- 2. The top face: the footprint diamond, top corner 16b px in from the left.
local cx = x0 + 16 * b
local deck = Image(W, H, ColorMode.RGB)
local topMask, bottomOf = {}, {}
for py = y0, y0 + h - 1 do for px = x0, x0 + w - 1 do
  local dx, dy = px + 0.5 - cx, py + 0.5 - y0
  local u, v = dy / 16 + dx / 32, dy / 16 - dx / 32
  if u >= 0 and v >= 0 and u <= a and v <= b then
    topMask[py * W + px] = true
    deck:drawPixel(px, py, TOP)
    if not bottomOf[px] or py > bottomOf[px] then bottomOf[px] = py end
    for k = 1, a - 1 do if math.abs(u - k) < 1 / 32 then deck:drawPixel(px, py, SEAM) end end
    for k = 1, b - 1 do if math.abs(v - k) < 1 / 32 then deck:drawPixel(px, py, SEAM) end end
  end
end end
-- Edges, the outermost 2 px of each row: rims behind the side corners, lips in front of them.
local leftCornerRow, rightCornerRow = y0 + 8 * b, y0 + 8 * a
local backLeft, backRight = {}, {}
for py = y0, y0 + h - 1 do
  local l, r
  for px = x0, x0 + w - 1 do if topMask[py * W + px] then l = l or px; r = px end end
  if l then
    for i = 0, 1 do
      if l + i <= r then deck:drawPixel(l + i, py, py < leftCornerRow and RIM or LIP_LEFT) end
      if r - i >= l then deck:drawPixel(r - i, py, py < rightCornerRow and RIM or LIP_RIGHT) end
    end
    if py < leftCornerRow then backLeft[#backLeft + 1] = {l, py} end
    if py < rightCornerRow then backRight[#backRight + 1] = {r, py} end
  end
end
-- Amber dots along the back rims, one every 8 rows (16 px across), away from the corners.
for _, edge in ipairs({backLeft, backRight}) do
  for i, p in ipairs(edge) do
    if i % 8 == 4 and i > 2 and i < #edge - 1 then deck:drawPixel(p[1], p[2], AMBER_RIM) end
  end
end
-- Sides: T px under the front edges, the left face lit and the right in shade, a darker bottom row, and a pair
-- of amber running lights every 8 px.
local bottomX = x0 + 16 * a
local mid = math.floor((T + 1) / 2)
for px = x0, x0 + w - 1 do
  local yb = bottomOf[px]
  if yb then
    local left = px < bottomX
    for i = 1, T do
      local c = left and SIDE_LEFT or SIDE_RIGHT
      if i == T then c = SIDE_LOW end
      deck:drawPixel(px, yb + i, c)
    end
    local k = (px - x0) % 8
    if (k == 3 or k == 4) and px > x0 + 2 and px < x0 + w - 3 and math.abs(px - bottomX) > 2 then
      deck:drawPixel(px, yb + mid, left and AMBER_LIT or AMBER_SHADE)
    end
  end
end

-- 3. A building with states (Design/StationStates.md) gets its deck in three kinds: lit, with the running lights off
-- (Dark, the fourth and fifth damaged stages, and the first half of PowerUp), and torn (Destroyed): lights off, the front
-- corner broken away down to girder stubs, and the plating scorched.
local function hash(x, y, s)
  local n = (x * 374761393 + y * 668265263 + s * 1274126177) % 4294967296
  n = ((n ~ (n >> 13)) * 1274126177) % 4294967296
  return ((n ~ (n >> 16)) % 10000) / 10000
end
local AMBERS = {[AMBER_LIT] = true, [AMBER_SHADE] = true, [AMBER_RIM] = true}
local unlit = deck:clone()
for py = 0, H - 1 do for px = 0, W - 1 do
  local v = unlit:getPixel(px, py)
  if AMBERS[v] then
    if topMask[py * W + px] then unlit:drawPixel(px, py, RIM)
    else unlit:drawPixel(px, py, px < bottomX and SIDE_LEFT or SIDE_RIGHT) end
  end
end end
local torn = unlit:clone()
do
  local fx, fy = cx + 16 * (a - b), y0 + 8 * (a + b)   -- the front corner
  local reach = 0.4 * (a + b) / 2                      -- how far the tear reaches in from it, in tiles
  local function inset(px, py)                          -- tiles in from the front corner, for a pixel on the top face
    local dx, dy = px + 0.5 - cx, py + 0.5 - y0
    local u, v = dy / 16 + dx / 32, dy / 16 - dx / 32
    return (a - u) + (b - v)
  end
  for py = 0, H - 1 do for px = 0, W - 1 do
    if app.pixelColor.rgbaA(torn:getPixel(px, py)) > 0 then
      local ty = topMask[py * W + px] and py or bottomOf[px]
      if ty then
        local edge = reach * (0.6 + 0.8 * hash(px // 3, 0, 5))
        local d = inset(px, ty)
        if d < edge then
          torn:drawPixel(px, py, 0)
        elseif topMask[py * W + px] and d < edge + 0.12 then
          torn:drawPixel(px, py, (px % 4 == 0) and RIM or SIDE_LOW)   -- the broken edge, with girder stubs
        elseif topMask[py * W + px] and hash(px // 2, py // 2, 9) > 0.7 then
          torn:drawPixel(px, py, SIDE_LEFT)                           -- scorch
        end
      end
    end
  end end
end
local kinds = {}
for _, tag in ipairs(spr.tags) do
  local first, last = tag.fromFrame.frameNumber, tag.toFrame.frameNumber
  for f = first, last do
    if tag.name == "Destroyed" then kinds[f] = torn
    elseif tag.name == "Dark" or tag.name == "Damaged4" or tag.name == "Damaged5" then kinds[f] = unlit
    elseif tag.name == "PowerUp" and (f - first) < (last - first + 1) / 2 then kinds[f] = unlit end
  end
end

-- 4. The deck goes just above BG; ground layers go.
local deckLayer = spr:newLayer()
deckLayer.name = "Deck"
deckLayer.stackIndex = 2
for _, fr in ipairs(spr.frames) do spr:newCel(deckLayer, fr.frameNumber, kinds[fr.frameNumber] or deck, Point(0, 0)) end
for n in (P["delete"] or ""):gmatch("[^,]+") do
  local found
  for _, l in ipairs(spr.layers) do if l.name == n then found = l end end
  assert(found, "no layer " .. n)
  spr:deleteLayer(found)
end

-- 5. Shadows cast on the old ground are kept only where they fall on the deck's top, recoloured.
local recolor = {}
for pair in (P["recolor"] or ""):gmatch("[^,]+") do
  local from, to = pair:match("(#%x+)>(#%x+)")
  recolor[hex(from)] = hex(to)
end
local only = P["cliponly"] or "all"
for n in (P["clip"] or ""):gmatch("[^,]+") do
  local layer
  for _, l in ipairs(spr.layers) do if l.name == n then layer = l end end
  assert(layer, "no layer " .. n)
  for _, cel in ipairs(layer.cels) do
    local img = Image(W, H, ColorMode.RGB)
    img:drawImage(cel.image, cel.position)
    for py = 0, H - 1 do for px = 0, W - 1 do
      local v = img:getPixel(px, py)
      if app.pixelColor.rgbaA(v) > 0 and (only == "all" or v == hex(only)) then
        if not topMask[py * W + px] then img:drawPixel(px, py, 0)
        elseif recolor[v] then img:drawPixel(px, py, recolor[v]) end
      end
    end end
    cel.image = img
    cel.position = Point(0, 0)
  end
end

-- 6. The footprint is the deck's top face, renamed to the deck's size.
local found = false
for _, s in ipairs(spr.slices) do
  if s.name:match("^Footprint_") then
    s.name = string.format("Footprint_%dx%d", a, b)
    s.bounds = Rectangle(x0, y0, w, h)
    found = true
  end
end
assert(found, "no footprint slice")
spr:saveAs(P["out"])
print(string.format("%s: Footprint_%dx%d at %d,%d, canvas %dx%d", app.fs.fileTitle(P["out"]), a, b, x0, y0, W, H))
