-- Station states: a scaffold deck (under construction) and a wrecked deck (destroyed), for one footprint size,
-- in the deck style of the starbase mockup. params: kind ("scaffold"|"wreck"), a, b, T, up (headroom px), out.
local HERE = debug.getinfo(1, "S").source:match("^@(.*[/\\])") or ""
local iso = dofile(HERE .. "Iso.lua")
local hex = iso.hex
local P = app.params
local a, b, T, UP = tonumber(P.a), tonumber(P.b), tonumber(P.T), tonumber(P.up)
local kind = P.kind
local W, H = 16 * (a + b), UP + 8 * (a + b) + T
local x0, y0, cx = 0, UP, 16 * b
local FRAMES = 4

local TOP, SEAM, RIM, LIP_L, LIP_R = hex("#394a50"), hex("#202e37"), hex("#577277"), hex("#819796"), hex("#577277")
local SIDE_L, SIDE_R, SIDE_LOW, VOID = hex("#202e37"), hex("#151d28"), hex("#10141f"), hex("#10141f")
local AMBER, AMBER2, RED, RED2 = hex("#e8c170"), hex("#de9e41"), hex("#cf573c"), hex("#a53030")
local SCORCH, SCORCH2 = hex("#151d28"), hex("#202e37")

-- Seeded noise, the same in every frame unless the frame is part of the seed.
local function hash(x, y, s)
  local n = (x * 374761393 + y * 668265263 + s * 2147483647) % 4294967296
  n = ((n ~ (n >> 13)) * 1274126177) % 4294967296
  return ((n ~ (n >> 16)) % 10000) / 10000
end
local function smooth(x, y, s, scale)   -- value noise on a grid of `scale` px
  local gx, gy = x / scale, y / scale
  local ix, iy = math.floor(gx), math.floor(gy)
  local fx, fy = gx - ix, gy - iy
  local function l(p, q, t) return p + (q - p) * (t * t * (3 - 2 * t)) end
  return l(l(hash(ix, iy, s), hash(ix + 1, iy, s), fx), l(hash(ix, iy + 1, s), hash(ix + 1, iy + 1, s), fx), fy)
end

-- The deck: top face, edges and sides. keep(u, v, px, py) says whether a top pixel exists; topColor may repaint it.
local function deck(img, keep, topColor, sides)
  local mask, bottomOf = {}, {}
  for py = y0, y0 + 8 * (a + b) - 1 do for px = x0, x0 + W - 1 do
    local dx, dy = px + 0.5 - cx, py + 0.5 - y0
    local u, v = dy / 16 + dx / 32, dy / 16 - dx / 32
    if u >= 0 and v >= 0 and u <= a and v <= b and keep(u, v, px, py) then
      mask[py * W + px] = {u, v}
      local c = TOP
      for k = 1, a - 1 do if math.abs(u - k) < 1 / 32 then c = SEAM end end
      for k = 1, b - 1 do if math.abs(v - k) < 1 / 32 then c = SEAM end end
      c = topColor and topColor(u, v, px, py, c) or c
      if c then img:drawPixel(px, py, c) end
      if not bottomOf[px] or py > bottomOf[px] then bottomOf[px] = py end
    end
  end end
  -- Edges: the outermost 2 px of each row of the top face.
  local leftRow, rightRow = y0 + 8 * b, y0 + 8 * a
  for py = y0, y0 + 8 * (a + b) - 1 do
    local l, r
    for px = x0, x0 + W - 1 do
      local m = mask[py * W + px]
      if m and m[1] > a - 0.01 or m and m[2] > b - 0.01 or m and (m[1] < 0.07 or m[2] < 0.07) then l = l or px; r = px end
    end
    if l then
      for i = 0, 1 do
        if mask[py * W + l + i] and l < cx then img:drawPixel(l + i, py, py < leftRow and RIM or LIP_L) end
        if mask[py * W + r - i] and r >= cx then img:drawPixel(r - i, py, py < rightRow and RIM or LIP_R) end
      end
    end
  end
  sides(img, bottomOf)
  return mask, bottomOf
end

local spr, layers = iso.sprite(W, H, {"Deck", "Build", "Lights"})
local bottomX = x0 + 16 * a

for f = 1, FRAMES do
  if f > 1 then spr:newFrame() end
  local deckImg, buildImg, lightImg = Image(W, H, ColorMode.RGB), Image(W, H, ColorMode.RGB), Image(W, H, ColorMode.RGB)
  local c = iso.new(buildImg, cx, y0)
  local cl = iso.new(lightImg, cx, y0)

  if kind == "scaffold" then
    -- The back half is plated; the front half is an open frame of girders, one bay a tile wide.
    local function keep(u, v)
      if u + v <= (a + b) * 0.55 then return true end
      local fu, fv = u % 1, v % 1
      return fu < 0.07 or fu > 0.93 or fv < 0.07 or fv > 0.93 or u > a - 0.07 or v > b - 0.07
    end
    local function topColor(u, v, px, py, col)
      if u + v > (a + b) * 0.55 then return ((px + py) % 4 < 2) and RIM or hex("#394a50") end
      return col
    end
    -- Sides: a truss, beams top and bottom and a zigzag between.
    local function sides(img, bottomOf)
      for px = x0, x0 + W - 1 do
        local yb = bottomOf[px]
        if yb then
          local left = px < bottomX
          local beam = left and hex("#577277") or hex("#394a50")
          img:drawPixel(px, yb + 1, beam)
          img:drawPixel(px, yb + T, SEAM)
          local period = 2 * (T - 1)
          local k = (px - x0) % period
          local z = k < T - 1 and k or period - k
          img:drawPixel(px, yb + 1 + z, left and SIDE_L or SIDE_R)
          if (px - x0) % 16 == 0 then for i = 1, T do img:drawPixel(px, yb + i, beam) end end
        end
      end
    end
    deck(deckImg, keep, topColor, sides)

    -- Scaffold towers on the back half, a crane on the back corner.
    local POLE = {top = hex("#de9e41"), left = hex("#be772b"), right = hex("#884b2b"), edge = hex("#e8c170"), base = hex("#602c2c")}
    local hgt = math.min(UP - 6, 8 + 4 * math.min(a, b))
    local towers = {}
    for i = 1, a - 1 do towers[#towers + 1] = {16 * i, 3} end
    for j = 1, b - 1 do towers[#towers + 1] = {3, 16 * j} end
    for _, t in ipairs(towers) do
      local X, Y = t[1], t[2]
      iso.box(c, X - 1, X + 1, Y - 1, Y + 1, 0, hgt, POLE)
      for z = 6, hgt - 1, 6 do iso.box(c, X - 1, X + 1, Y - 1, Y + 1, z, z + 1, {top = AMBER, left = AMBER2, right = hex("#be772b"), edge = AMBER, base = AMBER2}) end
    end
    -- Crane: a mast on the back corner and a jib swinging over the open bays.
    local CRANE = {top = hex("#c7cfcc"), left = hex("#a8b5b2"), right = hex("#819796"), edge = hex("#ebede9"), base = hex("#577277")}
    local mh = hgt + 6
    iso.box(c, 3, 5, 3, 5, 0, mh, CRANE)
    local reach = 8 * math.min(a, b) + 6
    iso.box(c, 4, 4 + reach, 3, 5, mh - 2, mh, CRANE)
    -- Hook line and a deck plate being lowered, rising and falling over the loop.
    local hx = 4 + reach - 2
    local drop = ({0, 1, 2, 1})[f]
    for z = mh - 2, 8 - drop, -1 do
      local sx, sy = math.floor(cx + hx - 4), math.floor(y0 + (hx + 4) / 2 - z)
      buildImg:drawPixel(sx, sy, hex("#577277"))
    end
    iso.box(c, hx - 3, hx + 3, 1, 7, 4 - drop, 6 - drop, {top = TOP, left = SEAM, right = SIDE_R, edge = RIM, base = SIDE_LOW})
    -- Welding sparks on the open frame, and amber warning lights on the tower tops blinking in turn.
    local weld = {{0.75, 0.6}, {0.6, 0.8}, {0.85, 0.85}, {0.7, 0.7}}
    local w = weld[f]
    local wx, wy = math.floor(cx + (w[1] * a - w[2] * b) * 16), math.floor(y0 + (w[1] * a + w[2] * b) * 8)
    lightImg:drawPixel(wx, wy, hex("#ebede9"))
    for k = 1, 4 do
      local ang = hash(k, f, 7) * 6.283
      local d = 1 + math.floor(hash(k, f, 9) * 3)
      lightImg:drawPixel(wx + math.floor(math.cos(ang) * d + 0.5), wy + math.floor(math.sin(ang) * d * 0.6 + 0.5), (k % 2 == 0) and hex("#a4dddb") or AMBER)
    end
    for i, t in ipairs(towers) do
      local on = (i + f) % 2 == 0
      local sx, sy = math.floor(cx + t[1] - t[2]), math.floor(y0 + (t[1] + t[2]) / 2 - hgt) - 1
      lightImg:drawPixel(sx, sy, on and AMBER or hex("#be772b"))
    end
    local tx, ty = math.floor(cx + 4 - 4), math.floor(y0 + 4 - mh) - 1
    lightImg:drawPixel(tx, ty, (f % 2 == 1) and RED or RED2)
  else
    -- Wreck: plates torn away at random and from the front corner, scorch over what is left.
    local seed = a * 10 + b
    local function keep(u, v, px, py)
      local front = (u / a + v / b) / 2
      local n = smooth(px, py, seed, 10)
      if front > 0.78 and n < (front - 0.78) * 7 + 0.3 then
        local fu, fv = u % 1, v % 1
        local bent = smooth(px, py, seed + 2, 5) > 0.45
        return bent and (fu < 0.07 or fv < 0.07)
      end
      return true
    end
    local function topColor(u, v, px, py, col)
      local hole = smooth(px, py, seed + 5, 7)
      if hole > 0.78 then
        return (smooth(px, py - 1, seed + 5, 7) <= 0.78) and SCORCH or VOID
      end
      local s = smooth(px, py, seed + 11, 9)
      if s > 0.7 then return SCORCH end
      if s > 0.6 then return SCORCH2 end
      if hash(px, py, seed) > 0.985 then return RIM end
      return col
    end
    local function sides(img, bottomOf)
      for px = x0, x0 + W - 1 do
        local yb = bottomOf[px]
        if yb then
          local left = px < bottomX
          local depth = T - math.floor(smooth(px, 0, seed + 3, 6) * 3)
          for i = 1, depth do img:drawPixel(px, yb + i, (i == depth) and SIDE_LOW or (left and SIDE_L or SIDE_R)) end
          if (px - x0) % 8 == 3 and hash(px, 0, seed) > 0.7 and depth > 3 then img:drawPixel(px, yb + 2, left and AMBER2 or hex("#be772b")) end
        end
      end
    end
    local mask = deck(deckImg, keep, topColor, sides)
    -- Rubble: broken wall stubs and bent girders, scaled to the deck.
    local GREY = {top = hex("#a8b5b2"), left = hex("#819796"), right = hex("#577277"), edge = hex("#c7cfcc"), base = hex("#394a50")}
    local BURNT = {top = hex("#819796"), left = hex("#577277"), right = hex("#394a50"), edge = hex("#a8b5b2"), base = hex("#202e37")}
    local count = math.max(3, math.floor(a * b * 0.8))
    local pieces = {}
    for k = 1, count do
      local X = 3 + hash(k, 1, seed) * (16 * a - 12)
      local Y = 3 + hash(k, 2, seed) * (16 * b - 12)
      if (X / (16 * a) + Y / (16 * b)) / 2 < 0.78 then
        local sx, sy = math.floor(4 + hash(k, 3, seed) * 7), math.floor(3 + hash(k, 4, seed) * 6)
        pieces[#pieces + 1] = {X, Y, sx, sy, math.floor(2 + hash(k, 5, seed) * (4 + 2 * math.min(a, b))), k}
      end
    end
    table.sort(pieces, function(p, q) return p[1] + p[2] < q[1] + q[2] end)
    for _, p in ipairs(pieces) do
      local X, Y, sx, sy, h, k = p[1], p[2], p[3], p[4], p[5], p[6]
      if k % 3 == 0 then
        iso.box(c, X, X + 1.5, Y, Y + 1.5, 0, h + 4, BURNT)                       -- a girder stub
        iso.box(c, X, X + 6, Y, Y + 1.5, h + 2, h + 4, BURNT)                     -- bent over
      else
        iso.box(c, X, X + sx, Y, Y + sy, 0, h, k % 2 == 0 and GREY or BURNT)
        iso.box(c, X + 1, X + sx * 0.6, Y + 1, Y + sy * 0.5, h, h + 2, BURNT)     -- a jagged top
      end
    end
    -- Embers glowing on the scorch, flickering, and a dead beacon mast.
    for py = y0, y0 + 8 * (a + b) - 1 do for px = x0, x0 + W - 1 do
      if mask[py * W + px] and buildImg:getPixel(px, py) == 0 and smooth(px, py, seed + 11, 9) > 0.62 and hash(px, py, seed + 1) > 0.88 then
        local t = hash(px, py, seed + 20 + f)
        if t > 0.35 then lightImg:drawPixel(px, py, t > 0.85 and AMBER or (t > 0.6 and RED or RED2)) end
      end
    end end
    -- Smoke wisps rising from two fires, a puff per frame.
    for k, src in ipairs({{0.45, 0.35}, {0.3, 0.6}}) do
      local X, Y = src[1] * 16 * a, src[2] * 16 * b
      local bx, by = math.floor(cx + X - Y), math.floor(y0 + (X + Y) / 2)
      lightImg:drawPixel(bx, by, ((f + k) % 2 == 0) and AMBER or RED)
      lightImg:drawPixel(bx + 1, by, RED2)
      for i = 0, 2 do
        local age = ((f - 1 + i * 4 / 3 + k) % 4) / 4
        local yy = by - 3 - math.floor(age * (8 + 2 * math.min(a, b)))
        local xx = bx + math.floor(age * 3)
        local r = age < 0.5 and 1 or 2
        for dy = -r + 1, r - 1 do for dx = -r, r - 1 do
          if yy + dy >= 0 then lightImg:drawPixel(xx + dx, yy + dy, age < 0.4 and hex("#a8b5b2") or (age < 0.75 and hex("#819796") or hex("#577277"))) end
        end end
      end
    end
  end

  spr:newCel(layers["Deck"], f, deckImg, Point(0, 0))
  spr:newCel(layers["Build"], f, buildImg, Point(0, 0))
  spr:newCel(layers["Lights"], f, lightImg, Point(0, 0))
  local fill = Image(W, H, ColorMode.RGB); fill:clear(hex("#090a14"))
  spr:newCel(spr.layers[1], f, fill, Point(0, 0))
  spr.frames[f].duration = 0.15
end
local slice = spr:newSlice(Rectangle(x0, y0, W, 8 * (a + b)))
slice.name = string.format("Footprint_%dx%d", a, b)
spr:saveAs(P.out)
print("saved", P.out, W, H)
