-- Renders a ship model at the 64 facings (Design.md: D1 = world +Y, then 5.625 degrees clockwise), with the engine
-- tags and the Pivot/Engine/Gun slices the game reads. Each pixel casts the isometric ray exactly into the model's
-- primitives (boxes, cylinders along the ship, spheres, rods, a dish) and is shaded by its surface normal into
-- Apollo ramps. params: model (a file in Models/, e.g. Battleship), out, preview ("1" for D1, D17, D33, D49 only).
local P = app.params
local pc = app.pixelColor
local function hex(s) return pc.rgba(tonumber(s:sub(2, 3), 16), tonumber(s:sub(4, 5), 16), tonumber(s:sub(6, 7), 16), 255) end
local function ramp(t) local r = {} for i, s in ipairs(t) do r[i] = hex(s) end return r end

-- Ramps, darkest first: 1 underside, 2 shade side, 3 lit side, 4 top, 5 highlight.
local RAMPS = {
  hull = ramp{"#454545", "#929292", "#b6b6b6", "#cacaca", "#e3e3e3"},
  stripe = ramp{"#715539", "#ff7d00", "#ffbe00", "#ffdf7d", "#ffdf7d"},
  red = ramp{"#412031", "#71001c", "#aa0000", "#ff0000", "#ff7d00"},
  nose = ramp{"#71001c", "#aa0000", "#ff0000", "#ff7d00", "#ffdf7d"},
  green = ramp{"#204128", "#00711c", "#00aa00", "#55ff55", "#beff00"},
  blue = ramp{"#002041", "#003971", "#005571", "#007dff", "#00beff"},
  window = ramp{"#202020", "#003971", "#005571", "#00beff", "#7ddfff"},
  dark = ramp{"#202020", "#2d2d2d", "#454545", "#717171", "#929292"},
  dish = ramp{"#717171", "#b6b6b6", "#cacaca", "#e3e3e3", "#e3e3e3"},
  panel = ramp{"#002041", "#003971", "#005571", "#007dff", "#00beff"},
  station = ramp{"#454545", "#717171", "#929292", "#b6b6b6", "#cacaca"},
  amber = ramp{"#ffbe00", "#ffbe00", "#ffdf7d", "#ffdf7d", "#ffdf7d"},
  redlamp = ramp{"#ff0000", "#ff0000", "#ff0000", "#ff0000", "#ff0000"},
  teal = ramp{"#003971", "#005571", "#007dff", "#00beff", "#7ddfff"},
  glint = ramp{"#7ddfff", "#7ddfff", "#7ddfff", "#7ddfff", "#7ddfff"},
  white = ramp{"#e3e3e3", "#e3e3e3", "#e3e3e3", "#e3e3e3", "#e3e3e3"},
  solar = ramp{"#002041", "#003971", "#0000aa", "#0000aa", "#5555ff"},
  solargrid = ramp{"#003971", "#005571", "#5555ff", "#5555ff", "#7d7dff"},
  yellow = ramp{"#717100", "#ffbe00", "#ffff00", "#ffff00", "#ffff7d"},
  hot = ramp{"#71001c", "#aa0000", "#ff4100", "#ff4100", "#ff7d00"},
  grille = ramp{"#141414", "#202020", "#2d2d2d", "#2d2d2d", "#454545"},
  black = ramp{"#141414", "#141414", "#141414", "#141414", "#202020"},
}
local GLOW = ramp{"#e3e3e3", "#7ddfff", "#00beff", "#007dff", "#005571", "#003971", "#002041"}
local LIGHT = {-0.2, 0.55, 0.8}
do local l = math.sqrt(LIGHT[1] ^ 2 + LIGHT[2] ^ 2 + LIGHT[3] ^ 2) for i = 1, 3 do LIGHT[i] = LIGHT[i] / l end end

-- Helpers for models: a rounded box centred on the ship's axis, and small boxes on both sides.
local function rb(f0, f1, w, z0, z1, rad, mat, extra)
  local p = {"rbox", f0, f1, -w, w, z0, z1, rad, mat}
  for k, v in pairs(extra or {}) do p[k] = v end
  return p
end
local function slots(list, f, w, z0, z1, side, mat)     -- small boxes on both sides at the given f positions
  for _, ff in ipairs(f) do
    list[#list + 1] = {"box", ff, ff + w, side - 1.2, side + 0.15, z0, z1, mat}
    list[#list + 1] = {"box", ff, ff + w, -side - 0.15, -side + 1.2, z0, z1, mat}
  end
end
-- A model file returns its table; it gets the helpers above as its argument.
local HERE = debug.getinfo(1, "S").source:match("^@(.*[/\\])") or ""
local function loadModel(name)
  local chunk = assert(loadfile(HERE .. "Models/" .. name .. ".lua"))
  return chunk({rb = rb, slots = slots})
end
local model = loadModel(P.model)
if model.mode == "station" then
  model.canvas = {16 * (model.a + model.b), model.up + 8 * (model.a + model.b) + 1}
  model.origin = {16 * model.b, model.up}
  model.engine, model.gun = {0, 0, 0}, {1, 0, 0}
end
local W, H = model.canvas[1], model.canvas[2]
local OX, OY = model.origin[1], model.origin[2]

-- Ship -> world for a heading: forward (hx, hy), right (rx, ry).
local FACINGS = 64
local function frame(n)
  local a = math.rad((n - 1) * 360 / FACINGS)
  local hx, hy = -math.sin(a), math.cos(a)
  return {hx = hx, hy = hy, rx = -hy, ry = hx}
end
local function toWorld(F, f, r, z) return f * F.hx + r * F.rx, f * F.hy + r * F.ry, z end
local function project(X, Y, Z) return OX + X - Y, OY + (X + Y) / 2 - Z end

-- Intersections: each returns t (larger is nearer the viewer), the normal in ship coordinates and the hit point.
-- The ray in ship coordinates: f = Qf + t Df, r = Qr + t Dr, z = t.
local function hitBox(p, R)
  local lo, hi = -math.huge, math.huge
  local axis, sign
  local Q, D = {R.Qf, R.Qr, 0}, {R.Df, R.Dr, 1}
  local B = {{p[2], p[3]}, {p[4], p[5]}, {p[6], p[7]}}
  for i = 1, 3 do
    if math.abs(D[i]) < 1e-6 then
      if Q[i] < B[i][1] or Q[i] > B[i][2] then return nil end
    else
      local t1, t2 = (B[i][1] - Q[i]) / D[i], (B[i][2] - Q[i]) / D[i]
      local tmin, tmax = math.min(t1, t2), math.max(t1, t2)
      lo = math.max(lo, tmin)
      if tmax < hi then hi = tmax; axis = i; sign = (t2 > t1) and 1 or -1 end
    end
  end
  if lo > hi then return nil end
  local n = {0, 0, 0}; n[axis] = sign
  return hi, n, {Q[1] + hi * D[1], Q[2] + hi * D[2], hi}
end
local function hitCylF(p, R)   -- axis along f at (r, z), radius, from f0 to f1
  local f0, f1, rc, zc, rad = p[2], p[3], p[4], p[5], p[6]
  local best, bn, bp
  local a = R.Dr * R.Dr + 1
  local b = 2 * (R.Dr * (R.Qr - rc) - zc)
  local c = (R.Qr - rc) ^ 2 + zc * zc - rad * rad
  local disc = b * b - 4 * a * c
  if disc >= 0 then
    local t = (-b + math.sqrt(disc)) / (2 * a)
    local f = R.Qf + t * R.Df
    if f >= f0 and f <= f1 then best = t; local r = R.Qr + t * R.Dr; bn = {0, (r - rc) / rad, (t - zc) / rad}; bp = {f, r, t} end
  end
  for _, fc in ipairs({f0, f1}) do
    if math.abs(R.Df) > 1e-6 then
      local t = (fc - R.Qf) / R.Df
      local r = R.Qr + t * R.Dr
      if (r - rc) ^ 2 + (t - zc) ^ 2 <= rad * rad and (not best or t > best) then best = t; bn = {fc == f1 and 1 or -1, 0, 0}; bp = {fc, r, t} end
    end
  end
  return best, bn, bp
end
local function hitSphere(p, R)
  local fc, rc, zc, rad = p[2], p[3], p[4], p[5]
  local a = R.Df * R.Df + R.Dr * R.Dr + 1
  local b = 2 * (R.Df * (R.Qf - fc) + R.Dr * (R.Qr - rc) - zc)
  local c = (R.Qf - fc) ^ 2 + (R.Qr - rc) ^ 2 + zc * zc - rad * rad
  local disc = b * b - 4 * a * c
  if disc < 0 then return nil end
  local t = (-b + math.sqrt(disc)) / (2 * a)
  if p.zmin and t < p.zmin then return nil end
  local f, r = R.Qf + t * R.Df, R.Qr + t * R.Dr
  return t, {(f - fc) / rad, (r - rc) / rad, (t - zc) / rad}, {f, r, t}
end
local function march(R, zlo, zhi, inside)
  local step = 0.15
  local t = zhi
  while t >= zlo do
    local f, r = R.Qf + t * R.Df, R.Qr + t * R.Dr
    local n = inside(f, r, t)
    if n then return t, n, {f, r, t} end
    t = t - step
  end
end
local function hitRod(p, R)
  local a, b, rad = {p[2], p[3], p[4]}, {p[5], p[6], p[7]}, p[8]
  local d = {b[1] - a[1], b[2] - a[2], b[3] - a[3]}
  local len2 = d[1] ^ 2 + d[2] ^ 2 + d[3] ^ 2
  return march(R, math.min(a[3], b[3]) - rad, math.max(a[3], b[3]) + rad, function(f, r, z)
    local q = {f - a[1], r - a[2], z - a[3]}
    local s = math.max(0, math.min(1, (q[1] * d[1] + q[2] * d[2] + q[3] * d[3]) / len2))
    local e = {q[1] - s * d[1], q[2] - s * d[2], q[3] - s * d[3]}
    local l = math.sqrt(e[1] ^ 2 + e[2] ^ 2 + e[3] ^ 2)
    if l <= rad then if l < 1e-6 then return {0, 0, 1} end return {e[1] / l, e[2] / l, e[3] / l} end
  end)
end
local function hitDish(p, R)    -- a paraboloid shell from its vertex along an axis: along = k perp^2, to the rim
  local v, ax, rad, depth = p[2], p[3], p[4], p[5]
  local k = depth / (rad * rad)
  local reach = rad + depth + 1
  return march(R, v[3] - reach, v[3] + reach, function(f, r, z)
    local q = {f - v[1], r - v[2], z - v[3]}
    local along = q[1] * ax[1] + q[2] * ax[2] + q[3] * ax[3]
    local perp2 = q[1] ^ 2 + q[2] ^ 2 + q[3] ^ 2 - along * along
    if perp2 > rad * rad then return nil end
    if math.abs(along - k * perp2) <= 0.6 then
      local n = {}
      for i = 1, 3 do n[i] = ax[i] - 2 * k * (q[i] - along * ax[i]) end
      local l = math.sqrt(n[1] ^ 2 + n[2] ^ 2 + n[3] ^ 2)
      return {n[1] / l, n[2] / l, n[3] / l, rim = perp2 > (rad - 1.2) ^ 2}
    end
  end)
end
local function hitCylZ(p, R)   -- axis vertical at (f, r), radius, from z0 to z1
  local fc, rc, rad, z0, z1 = p[2], p[3], p[4], p[5], p[6]
  local best, bn, bp
  local t = z1
  local f, r = R.Qf + t * R.Df, R.Qr + t * R.Dr
  if (f - fc) ^ 2 + (r - rc) ^ 2 <= rad * rad then best = t; bn = {0, 0, 1}; bp = {f, r, t} end
  local a = R.Df ^ 2 + R.Dr ^ 2
  local b = 2 * (R.Df * (R.Qf - fc) + R.Dr * (R.Qr - rc))
  local c = (R.Qf - fc) ^ 2 + (R.Qr - rc) ^ 2 - rad * rad
  local disc = b * b - 4 * a * c
  if a > 1e-9 and disc >= 0 then
    local tt = (-b + math.sqrt(disc)) / (2 * a)
    if tt >= z0 and tt <= z1 and (not best or tt > best) then
      local ff, rr = R.Qf + tt * R.Df, R.Qr + tt * R.Dr
      best = tt; bn = {(ff - fc) / rad, (rr - rc) / rad, 0}; bp = {ff, rr, tt}
    end
  end
  return best, bn, bp
end
local function hitRBox(p, R)
  local cf, cr, cz = (p[2] + p[3]) / 2, (p[4] + p[5]) / 2, (p[6] + p[7]) / 2
  local rad = p[8]
  local hf, hr, hz = (p[3] - p[2]) / 2 - rad, (p[5] - p[4]) / 2 - rad, (p[7] - p[6]) / 2 - rad
  local function sdf(f, r, z)
    local qf, qr, qz = math.abs(f - cf) - hf, math.abs(r - cr) - hr, math.abs(z - cz) - hz
    local out = math.sqrt(math.max(qf, 0) ^ 2 + math.max(qr, 0) ^ 2 + math.max(qz, 0) ^ 2)
    return out + math.min(math.max(qf, qr, qz), 0) - rad
  end
  local len = math.sqrt(R.Df ^ 2 + R.Dr ^ 2 + 1)
  local t = p[7] + 0.5
  for _ = 1, 96 do
    local f, r = R.Qf + t * R.Df, R.Qr + t * R.Dr
    local d = sdf(f, r, t)
    if d < 0.02 then
      local e = 0.05
      local n = {sdf(f + e, r, t) - sdf(f - e, r, t), sdf(f, r + e, t) - sdf(f, r - e, t), sdf(f, r, t + e) - sdf(f, r, t - e)}
      local l = math.sqrt(n[1] ^ 2 + n[2] ^ 2 + n[3] ^ 2)
      return t, {n[1] / l, n[2] / l, n[3] / l}, {f, r, t}
    end
    t = t - math.max(d / len, 0.02)
    if t < p[6] - 0.5 then return nil end
  end
end
local function hitRingZ(p, R)  -- a flat ring round a vertical axis at (f, r): inner and outer radius, from z0 to z1
  local fc, rc, ri, ro, z0, z1 = p[2], p[3], p[4], p[5], p[6], p[7]
  local best, bn, bp
  local function consider(t, n)
    if t >= z0 - 1e-6 and t <= z1 + 1e-6 and (not best or t > best) then
      best, bn, bp = t, n, {R.Qf + t * R.Df, R.Qr + t * R.Dr, t}
    end
  end
  local f, r = R.Qf + z1 * R.Df, R.Qr + z1 * R.Dr
  local d2 = (f - fc) ^ 2 + (r - rc) ^ 2
  if d2 >= ri * ri and d2 <= ro * ro then consider(z1, {0, 0, 1}) end
  local a = R.Df ^ 2 + R.Dr ^ 2
  if a > 1e-9 then
    local b = 2 * (R.Df * (R.Qf - fc) + R.Dr * (R.Qr - rc))
    -- The outer wall's near side, and the inner wall's far side, seen through the hole.
    for _, w in ipairs({{ro, 1}, {ri, -1}}) do
      local rad, side = w[1], w[2]
      local c = (R.Qf - fc) ^ 2 + (R.Qr - rc) ^ 2 - rad * rad
      local disc = b * b - 4 * a * c
      if disc >= 0 then
        local t = (-b + side * math.sqrt(disc)) / (2 * a)
        local ff, rr = R.Qf + t * R.Df, R.Qr + t * R.Dr
        consider(t, {side * (ff - fc) / rad, side * (rr - rc) / rad, 0})
      end
    end
  end
  return best, bn, bp
end
local HIT = {rbox = hitRBox, box = hitBox, cylf = hitCylF, cylz = hitCylZ, sphere = hitSphere, rod = hitRod, dish = hitDish, ringz = hitRingZ}

-- Renders one facing: colour, depth and part per pixel.
local function render(F, parts)
  local col, depth, part, normal = {}, {}, {}, {}
  local Df, Dr = F.hx + F.hy, F.rx + F.ry
  for py = 0, H - 1 do for px = 0, W - 1 do
    local u, v = px + 0.5 - OX, py + 0.5 - OY
    local X0, Y0 = v + u / 2, v - u / 2
    local sc = model.scale or 1
    local R = {Qf = (X0 * F.hx + Y0 * F.hy) / sc, Qr = (X0 * F.rx + Y0 * F.ry) / sc, Df = Df, Dr = Dr}
    local best, bn, bp, bpart
    for i, p in ipairs(parts) do
      local t, n, hp = HIT[p[1]](p, R)
      if t and (not best or t > best) then best, bn, bp, bpart = t, n, hp, i end
    end
    if best then
      local p = parts[bpart]
      local nw = {bn[1] * F.hx + bn[2] * F.rx, bn[1] * F.hy + bn[2] * F.ry, bn[3]}
      -- A dish seen from behind shows its back.
      if nw[1] + nw[2] + nw[3] < 0 then nw = {-nw[1], -nw[2], -nw[3]}; bn = {-bn[1], -bn[2], -bn[3], rim = bn.rim} end
      local b = nw[1] * LIGHT[1] + nw[2] * LIGHT[2] + nw[3] * LIGHT[3]
      local idx = b > 0.72 and 4 or (b > 0.3 and 3 or 2)
      if nw[3] < -0.35 then idx = 1 end          -- the hull rounding under catches no light
      local mat = p[#p]
      if type(mat) ~= "string" then for j = #p, 1, -1 do if type(p[j]) == "string" and j > 1 then mat = p[j] break end end end
      local rampName = mat
      local top = bn[3] > 0.9
      if p.stripeTop and top then
        local e, g = model.engine[1], model.gun[1]
        local s = (bp[1] - e) / (g - e)
        if s >= 0.3 and s <= 0.75 and (p[5] - p[4] < 3 or math.abs(bp[2]) < (model.stripeHalf or 1.1)) then rampName = "stripe" end
      end
      if p.cargo then
        if not top and math.floor(bp[1]) % 3 == 0 then idx = math.max(1, idx - 1) end
        if top and math.abs(bp[2]) < 1 then idx = 5 end
      end
      if bn.rim then idx = math.min(5, idx + 1) end
      if rampName == "dome" then
        local th = math.asin(math.max(-1, math.min(1, nw[3])))
        local band = math.floor(th / 0.33)
        local ph = math.atan(nw[2], nw[1]) + band * math.pi / 7
        local u = ph * 7 / (2 * math.pi)
        local onLat = math.abs(th - math.floor(th / 0.33 + 0.5) * 0.33) < 0.045
        local onLon = math.abs(u - math.floor(u + 0.5)) < 0.06 * (1 + th)
        if onLat or onLon then rampName = "hull"; idx = math.max(2, idx)
        elseif b > 0.93 then rampName = "glint"
        else rampName = "green" end
      end
      if rampName == "glass" then
        -- The energy dome with darker panels, so its bright lattice and white core stand out against them.
        -- p.pulse (0 to 1) widens the core and lights the lattice and the panels.
        local th = math.asin(math.max(-1, math.min(1, nw[3])))
        local band = math.floor(th / 0.42)
        local ph = math.atan(nw[2], nw[1]) + band * math.pi / 6
        local u = ph * 6 / (2 * math.pi)
        local onLat = math.abs(th - math.floor(th / 0.42 + 0.5) * 0.42) < 0.06
        local onLon = math.abs(u - math.floor(u + 0.5)) < 0.05 * (1 + th)
        local facing = (nw[1] + nw[2] + nw[3]) / math.sqrt(3)
        local pulse = p.pulse or 0
        if facing > 0.985 - 0.035 * pulse then rampName = "white"
        elseif onLat or onLon then rampName = (facing > 0.93 - 0.2 * pulse or pulse > 0.6) and "white" or "glint"
        else rampName = "teal"; idx = facing > 0.93 - 0.25 * pulse and 4 or ((b > 0.2 - 1.2 * pulse) and 3 or 2) end
      end
      if rampName == "energy" then
        -- A glowing geodesic shield: cyan panels, a bright lattice, and a white core where it faces the viewer.
        -- p.pulse (0 to 1) brightens the lattice and widens the core.
        local th = math.asin(math.max(-1, math.min(1, nw[3])))
        local band = math.floor(th / 0.5)
        local ph = math.atan(nw[2], nw[1]) + band * math.pi / 5
        local u = ph * 5 / (2 * math.pi)
        local onLat = math.abs(th - math.floor(th / 0.5 + 0.5) * 0.5) < 0.05
        local onLon = math.abs(u - math.floor(u + 0.5)) < 0.045 * (1 + th)
        local facing = (nw[1] + nw[2] + nw[3]) / math.sqrt(3)
        local pulse = p.pulse or 0
        if facing > 0.99 - 0.006 * pulse then rampName = "white"
        elseif onLat or onLon then rampName = (pulse > 0.75 or facing > 0.96) and "white" or "glint"
        else rampName = "teal"; idx = (facing > 0.95 - 0.02 * pulse) and 5 or ((b > -0.05) and 4 or 3) end
      end
      local key = py * W + px
      col[key] = {rampName, idx, top}
      depth[key] = best * (model.scale or 1)
      part[key] = bpart
      normal[key] = bn
    end
  end end
  -- Edges: a top pixel above a side of the same part catches the light; the lowest pixel of a column goes darker.
  local img = Image(W, H, ColorMode.RGB)
  for py = 0, H - 1 do for px = 0, W - 1 do
    local key = py * W + px
    local c = col[key]
    if c then
      local idx = c[2]
      local below = col[key + W]
      if c[3] and below and not below[3] and part[key + W] == part[key] then idx = 5 end
      if not below then idx = math.max(1, idx - 1) end
      if model.seams then
        -- Where a nearer block overlaps this one, a one-step darker seam separates them.
        for _, d in ipairs({-1, 1, -W, W}) do
          if part[key + d] and part[key + d] ~= part[key] and depth[key + d] > depth[key] + 1.5 then idx = math.max(1, idx - 1) break end
        end
      end
      img:drawPixel(px, py, RAMPS[c[1]][idx])
    end
  end end
  return img, depth
end

-- The plume behind the engines: `len` px long, its colours fading back, hidden where the hull is nearer.
local function glow(F, depth, len, flick)
  local img = Image(W, H, ColorMode.RGB)
  if len <= 0 then return img end
  local e = model.engine
  if model.glowCone then
    -- A cone: widest at the nozzle, tapering to the tail, spread across the plume's own direction on screen, with a
    -- hot core and cooler edges. Drawn far end first so nearer, brighter samples win.
    local sc = model.scale or 1
    local X0, Y0, Z0 = toWorld(F, e[1] * sc, e[2] * sc, e[3] * sc)
    local X1, Y1, Z1 = toWorld(F, (e[1] - 1) * sc, e[2] * sc, e[3] * sc)
    local ax, ay = project(X0, Y0, Z0)
    local bx, by = project(X1, Y1, Z1)
    local ux, uy = bx - ax, by - ay
    local ul = math.sqrt(ux * ux + uy * uy)
    local px, py = -uy / ul, ux / ul
    for k = len * 4, 0, -1 do
      local d = k / 4
      local X, Y, Z = toWorld(F, (e[1] - d / sc) * sc, e[2] * sc, e[3] * sc)
      local sx, sy = project(X, Y, Z)
      local half = model.glowWidth / 2 * (1 - d / (len + 1)) ^ 0.7
      local base = d * #GLOW / (len + 1) + ((flick and ((k + flick) % 5 == 0)) and 0.6 or 0)
      for j = -half, half + 0.01, 0.5 do
        local x, y = math.floor(sx + px * j + 0.5), math.floor(sy + py * j + 0.5)
        local s = math.min(#GLOW, 1 + math.floor(base + math.abs(j) * 1.1))
        if x >= 0 and x < W and y >= 0 and y < H then
          local key = y * W + x
          if not depth[key] or Z > depth[key] then
            local cur = img:getPixel(x, y)
            local keep = true
            for i, c in ipairs(GLOW) do if cur == c and i <= s then keep = false end end
            if keep then img:drawPixel(x, y, GLOW[s]) end
          end
        end
      end
    end
    return img
  end
  for _, off in ipairs(model.glowOffsets) do
    for k = len * 2, 0, -1 do
      local d = k / 2
      local sc = model.scale or 1
      local X, Y, Z = toWorld(F, (e[1] - d / sc) * sc, (e[2] + off) * sc, e[3] * sc)
      local sx, sy = project(X, Y, Z)
      local shade = math.min(#GLOW, 1 + math.floor(d * #GLOW / (len + 1) + (flick and ((k + flick) % 3 == 0) and 0.6 or 0)))
      local w = (d < len * 0.6) and model.glowWidth or 1
      for dx = -(w - 1), w - 1 do for dy = -(w > 1 and 1 or 0), 0 do
        local x, y = math.floor(sx + dx * 0.5), math.floor(sy + dy)
        if x >= 0 and x < W and y >= 0 and y < H then
          local key = y * W + x
          local s = shade + ((dx ~= 0 or dy ~= 0) and 1 or 0)
          if s <= #GLOW and (not depth[key] or Z > depth[key]) then
            local cur = img:getPixel(x, y)
            local keep = true
            for i, c in ipairs(GLOW) do if cur == c and i <= s then keep = false end end
            if keep then img:drawPixel(x, y, GLOW[s]) end
          end
        end
      end end
    end
  end
  return img
end

if model.mode == "station" then
  local spr = Sprite(W, H, ColorMode.RGB)
  spr.layers[1].name = "BG"
  local layer = spr:newLayer(); layer.name = "Station"
  local F = frame(FACINGS * 3 // 4 + 1) -- D49: forward is +X and right is +Y, so ship coordinates are world coordinates
  for fr = 1, model.frames do
    if fr > 1 then spr:newFrame() end
    local fill = Image(W, H, ColorMode.RGB); fill:clear(hex("#000000"))
    spr:newCel(spr.layers[1], fr, fill, Point(0, 0))
    local img = render(F, model.parts(fr))
    spr:newCel(layer, fr, img, Point(0, 0))
    spr.frames[fr].duration = model.duration
  end
  local sl = spr:newSlice(Rectangle(0, model.up, W, 8 * (model.a + model.b)))
  sl.name = string.format("Footprint_%dx%d", model.a, model.b)
  spr:saveAs(P.out)
  print("saved station", model.frames, "frames", W, H)
  return
end
local spr = Sprite(W, H, ColorMode.RGB)
spr.layers[1].name = "BG"
local hullLayer = spr:newLayer(); hullLayer.name = "Hull"
local glowLayer = spr:newLayer(); glowLayer.name = "Glow"
local PHASES = {
  {"Start", {{0, 0.1}, {3, 0.08}, {5, 0.08}, {7, 0.08}}},
  {"Loop", {{8, 0.08}, {9, 0.08}, {7, 0.08}, {8, 0.08}, {9, 0.08}, {8, 0.08}}},
  {"Stop", {{6, 0.12}, {4, 0.12}, {2, 0.12}}},
}
local dirs = {}
if P.preview == "1" then dirs = {1, 17, 33, 49} else for n = 1, FACINGS do dirs[#dirs + 1] = n end end
local frameNo = 0
local tags = {}
for _, n in ipairs(dirs) do
  local F = frame(n)
  local hull, depth = render(F, model.parts)
  for _, ph in ipairs(PHASES) do
    local first = frameNo + 1
    for i, g in ipairs(ph[2]) do
      frameNo = frameNo + 1
      if frameNo > 1 then spr:newFrame() end
      local fill = Image(W, H, ColorMode.RGB); fill:clear(hex("#000000"))
      spr:newCel(spr.layers[1], frameNo, fill, Point(0, 0))
      spr:newCel(hullLayer, frameNo, hull, Point(0, 0))
      spr:newCel(glowLayer, frameNo, glow(F, depth, math.floor(g[1] * (model.glowLen or 1) + 0.5), ph[1] == "Loop" and i or nil), Point(0, 0))
      spr.frames[frameNo].duration = g[2]
    end
    tags[#tags + 1] = {string.format("Engine_D%d_%s", n, ph[1]), first, frameNo}
    if ph[1] == "Start" then tags[#tags + 1] = {string.format("Idle_D%d", n), first, first} end
  end
  for _, s in ipairs({{"Pivot", model.pivot}, {"Engine", model.engine}, {"Gun", model.gun}}) do
    local sc = model.scale or 1
    local sx, sy = project(toWorld(F, s[2][1] * sc, s[2][2] * sc, s[2][3] * sc))
    local sl = spr:newSlice(Rectangle(math.floor(sx), math.floor(sy), 1, 1))
    sl.name = string.format("%s_D%d", s[1], n)
  end
end
for _, t in ipairs(tags) do local tag = spr:newTag(t[2], t[3]); tag.name = t[1] end
spr:saveAs(P.out)
print("saved", frameNo, "frames")
