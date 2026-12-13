-- Isometric drawing on the 2:1 grid, in world units where one 32 x 16 tile is 16 units:
-- screen x = ox + (X - Y), screen y = oy + (X + Y) / 2 - Z. Every shape is rasterised by testing pixel centres, so
-- edges step 2 px across for 1 px down, as the tiles do.
local M = {}
local pc = app.pixelColor
function M.hex(s) return pc.rgba(tonumber(s:sub(2, 3), 16), tonumber(s:sub(4, 5), 16), tonumber(s:sub(6, 7), 16), 255) end

function M.new(img, ox, oy) return {img = img, ox = ox, oy = oy} end

-- Screen pixel centre -> world point on a plane.
local function onTop(c, px, py, Z)    -- plane Z = const: returns X, Y
  local d = px + 0.5 - c.ox            -- X - Y
  local s = 2 * (py + 0.5 - c.oy + Z)  -- X + Y
  return (s + d) / 2, (s - d) / 2
end
local function onLeft(c, px, py, Y)   -- plane Y = const (faces down-left): returns X, Z
  local X = px + 0.5 - c.ox + Y
  return X, c.oy + (X + Y) / 2 - (py + 0.5)
end
local function onRight(c, px, py, X)  -- plane X = const (faces down-right): returns Y, Z
  local Y = X - (px + 0.5 - c.ox)
  return Y, c.oy + (X + Y) / 2 - (py + 0.5)
end

local function screenBox(c, X0, X1, Y0, Y1, Z0, Z1)
  local xs, ys = {}, {}
  for _, X in ipairs({X0, X1}) do for _, Y in ipairs({Y0, Y1}) do for _, Z in ipairs({Z0, Z1}) do
    xs[#xs + 1] = c.ox + X - Y; ys[#ys + 1] = c.oy + (X + Y) / 2 - Z
  end end end
  local function lo(t) local m = t[1] for _, v in ipairs(t) do m = math.min(m, v) end return math.max(0, math.floor(m) - 1) end
  local function hi(t) local m = t[1] for _, v in ipairs(t) do m = math.max(m, v) end return math.ceil(m) + 1 end
  return lo(xs), math.min(c.img.width - 1, hi(xs)), lo(ys), math.min(c.img.height - 1, hi(ys))
end

-- A solid box: top, left (Y = Y1) and right (X = X1) faces, with a lit top edge and a dark base edge.
-- col: {top, left, right, edge (top front edges), base (bottom edges)}.
function M.box(c, X0, X1, Y0, Y1, Z0, Z1, col)
  local x0, x1, y0, y1 = screenBox(c, X0, X1, Y0, Y1, Z0, Z1)
  for py = y0, y1 do for px = x0, x1 do
    local X, Y = onTop(c, px, py, Z1)
    local colr
    if X >= X0 and X <= X1 and Y >= Y0 and Y <= Y1 then
      colr = col.top
      if (X1 - X) < 1.0 or (Y1 - Y) < 1.0 then colr = col.edge end
    else
      local lx, lz = onLeft(c, px, py, Y1)
      if lx >= X0 and lx <= X1 and lz >= Z0 and lz <= Z1 then
        colr = col.left
        if lz - Z0 < 1 then colr = col.base end
      else
        local ry, rz = onRight(c, px, py, X1)
        if ry >= Y0 and ry <= Y1 and rz >= Z0 and rz <= Z1 then
          colr = col.right
          if rz - Z0 < 1 then colr = col.base end
          if Y1 - ry < 1.0 then colr = col.corner or col.edge end
        end
      end
    end
    if colr then c.img:drawPixel(px, py, colr) end
  end end
end

-- A rectangle on a face: face "left" at Y = plane (u = X) or "right" at X = plane (u = Y); u and z ranges.
-- fn(u, z) may return a colour per pixel instead of colr.
function M.faceRect(c, face, plane, u0, u1, z0, z1, colr, fn)
  local X0, X1, Y0, Y1
  if face == "left" then X0, X1, Y0, Y1 = u0, u1, plane, plane else X0, X1, Y0, Y1 = plane, plane, u0, u1 end
  local x0, x1, y0, y1 = screenBox(c, X0, X1, Y0, Y1, z0, z1)
  for py = y0, y1 do for px = x0, x1 do
    local u, z
    if face == "left" then u, z = onLeft(c, px, py, plane) else u, z = onRight(c, px, py, plane) end
    if u >= u0 and u <= u1 and z >= z0 and z <= z1 then
      local v = fn and fn(u - u0, z - z0) or colr
      if v then c.img:drawPixel(px, py, v) end
    end
  end end
end

-- A rectangle on a top face at height Z.
function M.topRect(c, X0, X1, Y0, Y1, Z, colr, fn)
  local x0, x1, y0, y1 = screenBox(c, X0, X1, Y0, Y1, Z, Z)
  for py = y0, y1 do for px = x0, x1 do
    local X, Y = onTop(c, px, py, Z)
    if X >= X0 and X <= X1 and Y >= Y0 and Y <= Y1 then
      local v = fn and fn(X - X0, Y - Y0) or colr
      if v then c.img:drawPixel(px, py, v) end
    end
  end end
end

-- A stroke on a face, from (u0, z0) to (u1, z1), half-width hw, in face units.
function M.faceLine(c, face, plane, u0, z0, u1, z1, hw, colr)
  local umin, umax = math.min(u0, u1) - hw, math.max(u0, u1) + hw
  local zmin, zmax = math.min(z0, z1) - hw, math.max(z0, z1) + hw
  local du, dz = u1 - u0, z1 - z0
  local len2 = du * du + dz * dz
  M.faceRect(c, face, plane, umin, umax, zmin, zmax, nil, function(uu, zz)
    local u, z = uu + umin, zz + zmin
    local t = len2 > 0 and math.max(0, math.min(1, ((u - u0) * du + (z - z0) * dz) / len2)) or 0
    local eu, ez = u - (u0 + t * du), z - (z0 + t * dz)
    if eu * eu + ez * ez <= hw * hw then return colr end
  end)
end

-- A new RGB sprite with a BG layer (filled #000000) and the named drawing layers above it; returns sprite, layers.
function M.sprite(w, h, names)
  local spr = Sprite(w, h, ColorMode.RGB)
  local bg = spr.layers[1]
  bg.name = "BG"
  local fill = Image(w, h, ColorMode.RGB); fill:clear(M.hex("#000000"))
  spr:newCel(bg, 1, fill, Point(0, 0))
  local layers = {}
  for _, n in ipairs(names) do
    local l = spr:newLayer(); l.name = n; layers[n] = l
  end
  return spr, layers
end

return M
