-- Seeded rocks and planets in Apollo colours, lit from the top left, no dithering.
local M = {}
local pc = app.pixelColor
local function hex(s) return pc.rgba(tonumber(s:sub(2, 3), 16), tonumber(s:sub(4, 5), 16), tonumber(s:sub(6, 7), 16), 255) end
M.hex = hex

-- A small LCG so a seed always gives the same rock.
function M.rng(seed)
  local s = seed % 2147483647
  if s <= 0 then s = s + 2147483646 end
  return function() s = (s * 16807) % 2147483647; return (s - 1) / 2147483646 end
end

local LX, LY, LZ = -0.55, -0.65, 0.52
do local n = math.sqrt(LX * LX + LY * LY + LZ * LZ); LX, LY, LZ = LX / n, LY / n, LZ / n end

local ROCK = {"#202020", "#2d2d2d", "#454545", "#717171", "#929292", "#b6b6b6"}

-- Draws a lumpy cratered asteroid centred at (cx, cy) with radius R into img; returns a mask table [y*W+x] = true.
-- opts: craters (count), squash (vertical scale), hot ({u, v, r} a molten spot in rock-relative units, -1..1).
function M.asteroid(img, cx, cy, R, seed, opts)
  opts = opts or {}
  local rnd = M.rng(seed)
  local harmonics = {}
  for k = 2, 6 do harmonics[#harmonics + 1] = {k = k, a = (0.05 + rnd() * 0.07) / math.sqrt(k - 1), p = rnd() * math.pi * 2} end
  local craters = {}
  for i = 1, (opts.craters or 4) do
    local ang, dist = rnd() * math.pi * 2, math.sqrt(rnd()) * 0.65
    craters[#craters + 1] = {u = math.cos(ang) * dist, v = math.sin(ang) * dist, r = 0.12 + rnd() * 0.16}
  end
  local squash = opts.squash or 0.88
  local ramp = {}
  for i, c in ipairs(ROCK) do ramp[i] = hex(c) end
  local W = img.width
  local mask = {}
  local function radiusAt(theta)
    local r = 1
    for _, h in ipairs(harmonics) do r = r + h.a * math.cos(h.k * theta + h.p) end
    return r
  end
  -- Surface grain: a fixed hash per pixel, so the bands break up the same way every time.
  local function grain(x, y) local v = math.sin(x * 12.9898 + y * 78.233 + seed) * 43758.5453; return v - math.floor(v) end
  for y = math.floor(cy - R * 1.4), math.ceil(cy + R * 1.4) do
    for x = math.floor(cx - R * 1.4), math.ceil(cx + R * 1.4) do
      if x >= 0 and y >= 0 and x < W and y < img.height then
        local dx, dy = (x + 0.5 - cx) / R, (y + 0.5 - cy) / (R * squash)
        local rr = math.sqrt(dx * dx + dy * dy)
        local edge = radiusAt(math.atan(dy, dx))
        if rr <= edge then
          local u, v = dx / edge, dy / edge
          local nz = math.sqrt(math.max(0, 1 - u * u - v * v))
          local i = u * LX + v * LY + nz * LZ
          for _, cr in ipairs(craters) do
            local ou, ov = (u - cr.u) / cr.r, (v - cr.v) / cr.r
            local d2 = ou * ou + ov * ov
            if d2 <= 1 then
              -- A bowl: the wall facing the light is the far one (down right).
              local wall = -(ou * LX + ov * LY)
              i = i * 0.35 + 0.35 * wall - 0.2
              if d2 > 0.7 and wall < -0.2 then i = i + 0.35 end   -- the lit rim on the near side
            end
          end
          i = i + (grain(x, y) - 0.5) * 0.16
          local idx = math.floor((i + 0.9) / 1.8 * (#ramp - 1)) + 1
          idx = math.max(1, math.min(#ramp - 1, idx))
          if i > 0.88 then idx = #ramp end
          -- Silhouette on the shadow side.
          if rr > edge - 1.1 / R and (u * LX + v * LY) > 0.1 then idx = 1 end
          local colr = ramp[idx]
          if opts.hot then
            local hu, hv = (u - opts.hot[1]) / opts.hot[3], (v - opts.hot[2]) / opts.hot[3]
            local h2 = hu * hu + hv * hv
            if h2 <= 1 then
              local heat = 1 - h2 + (grain(x, y) - 0.5) * 0.2
              colr = hex(heat > 0.75 and "#ffdf7d" or heat > 0.5 and "#ffbe00" or heat > 0.25 and "#ff7d00" or "#ff0000")
            end
          end
          img:drawPixel(x, y, colr)
          mask[y * W + x] = true
        end
      end
    end
  end
  return mask
end

-- 3D value noise on the unit sphere, so a planet's land has no seam.
local function hash3(x, y, z, seed)
  local v = math.sin(x * 127.1 + y * 311.7 + z * 74.7 + seed * 13.13) * 43758.5453
  return v - math.floor(v)
end
local function noise3(x, y, z, seed)
  local xi, yi, zi = math.floor(x), math.floor(y), math.floor(z)
  local xf, yf, zf = x - xi, y - yi, z - zi
  local function s(t) return t * t * (3 - 2 * t) end
  local u, v, w = s(xf), s(yf), s(zf)
  local function lerp(a, b, t) return a + (b - a) * t end
  local function h(dx, dy, dz) return hash3(xi + dx, yi + dy, zi + dz, seed) end
  return lerp(lerp(lerp(h(0, 0, 0), h(1, 0, 0), u), lerp(h(0, 1, 0), h(1, 1, 0), u), v),
              lerp(lerp(h(0, 0, 1), h(1, 0, 1), u), lerp(h(0, 1, 1), h(1, 1, 1), u), v), w)
end
local function fbm(x, y, z, seed)
  local sum, amp, f = 0, 0.5, 1
  for _ = 1, 4 do sum = sum + amp * noise3(x * f, y * f, z * f, seed); amp = amp * 0.5; f = f * 2 end
  return sum
end

-- An earth-like planet of radius R centred at (cx, cy), with an atmosphere rim on the lit side.
function M.planet(img, cx, cy, R, seed)
  local LX, LY, LZ = -0.45, -0.35, 0.82
  do local n = math.sqrt(LX * LX + LY * LY + LZ * LZ); LX, LY, LZ = LX / n, LY / n, LZ / n end
  local OCEAN = {hex("#141414"), hex("#002041"), hex("#003971"), hex("#005571"), hex("#007dff")}
  local LAND = {hex("#141414"), hex("#204128"), hex("#00711c"), hex("#00aa00"), hex("#55ff55")}
  local CLOUD = {hex("#2d2d2d"), hex("#454545"), hex("#929292"), hex("#cacaca"), hex("#e3e3e3")}
  local ATMOS_IN, ATMOS_OUT = hex("#00beff"), hex("#007dff")
  for y = math.floor(cy - R - 3), math.ceil(cy + R + 3) do
    for x = math.floor(cx - R - 3), math.ceil(cx + R + 3) do
      if x >= 0 and y >= 0 and x < img.width and y < img.height then
        local u, v = (x + 0.5 - cx) / R, (y + 0.5 - cy) / R
        local r2 = u * u + v * v
        if r2 <= 1 then
          local nz = math.sqrt(1 - r2)
          local light = u * LX + v * LY + nz * LZ
          local band = math.max(1, math.min(5, math.floor((light + 0.2) / 1.05 * 5) + 1))
          local land = fbm(u * 3.4 + 5, v * 3.4 + 3, nz * 3.4, seed)
          local cloud = fbm(u * 6 + 11, v * 10 + 2, nz * 6, seed + 7)
          local colr
          if cloud > 0.64 then colr = CLOUD[band]
          elseif land > 0.52 then colr = LAND[band]
          else colr = OCEAN[band] end
          -- The limb on the lit side glows with atmosphere.
          if r2 > 0.955 and (u * LX + v * LY) > 0.15 then colr = ATMOS_IN end
          img:drawPixel(x, y, colr)
        else
          local d = math.sqrt(r2) - 1
          if d * R <= 1.2 and (u * LX + v * LY) > 0.25 then img:drawPixel(x, y, ATMOS_OUT) end
        end
      end
    end
  end
end

return M
