-- Renders a ship model at the 64 facings (Design.md: D1 = world +Y, then 5.625 degrees clockwise), with the engine
-- tags and the Pivot/Engine/Gun slices the game reads. Each pixel casts the isometric ray exactly into the model's
-- primitives (boxes, cylinders along the ship, spheres, rods, a dish) and is shaded by its surface normal into
-- Apollo ramps. params: model (a file in Models/, e.g. Battleship), out, preview ("1" for D1, D17, D33, D49 only),
-- only (stations: the tags to render, one frame each, for review).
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
  -- The station states (Design/StationStates.md): lights switched off, cold glass, scorch and a dead lamp.
  unlit = ramp{"#202020", "#202020", "#2d2d2d", "#2d2d2d", "#454545"},
  coldglass = ramp{"#002041", "#002041", "#003971", "#003971", "#005571"},
  soot = ramp{"#141414", "#202020", "#2d2d2d", "#454545", "#454545"},
  rust = ramp{"#412031", "#412031", "#71001c", "#71001c", "#aa0000"},
  deadlamp = ramp{"#412031", "#412031", "#412031", "#412031", "#71001c"},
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
  return chunk({rb = rb, slots = slots, here = HERE})
end
local model = loadModel(P.model)
if model.mode == "station" then
  -- pad widens the canvas on both sides, for a station that reaches past its footprint; down adds rows below it, for
  -- parts that hang under the footprint.
  model.pad = model.pad or 0
  model.canvas = {16 * (model.a + model.b) + 2 * model.pad, model.up + 8 * (model.a + model.b) + 1 + (model.down or 0)}
  model.origin = {16 * model.b + model.pad, model.up}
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
-- A torus on any axis: centre, unit axis, ring radius and tube radius. bands = n paints n bands of bandMat round it,
-- each bandWidth (default a quarter) of its share of the arc; phase (degrees) turns them, for a ring that spins.
local function hitTorus(p, R)
  local c, ax, rr, tr = p[2], p[3], p[4], p[5]
  local reach = rr + tr
  local u
  if math.abs(ax[3]) < 0.9 then u = {ax[2], -ax[1], 0} else u = {1, 0, 0} end
  local ul = math.sqrt(u[1] ^ 2 + u[2] ^ 2 + u[3] ^ 2); u = {u[1] / ul, u[2] / ul, u[3] / ul}
  local v = {ax[2] * u[3] - ax[3] * u[2], ax[3] * u[1] - ax[1] * u[3], ax[1] * u[2] - ax[2] * u[1]}
  return march(R, c[3] - reach, c[3] + reach, function(f, r, z)
    local q = {f - c[1], r - c[2], z - c[3]}
    local along = q[1] * ax[1] + q[2] * ax[2] + q[3] * ax[3]
    local perp = {q[1] - along * ax[1], q[2] - along * ax[2], q[3] - along * ax[3]}
    local pl = math.sqrt(perp[1] ^ 2 + perp[2] ^ 2 + perp[3] ^ 2)
    if pl < 1e-6 then return nil end
    local d = math.sqrt((pl - rr) ^ 2 + along * along)
    if d > tr then return nil end
    local n = {}
    for i = 1, 3 do n[i] = (q[i] - rr * perp[i] / pl) / math.max(d, 1e-6) end
    if p.bands then
      local ang = math.deg(math.atan(perp[1] * v[1] + perp[2] * v[2] + perp[3] * v[3], perp[1] * u[1] + perp[2] * u[2] + perp[3] * u[3]))
      local k = ((ang + (p.phase or 0)) % 360) * p.bands / 360
      if k - math.floor(k) < (p.bandWidth or 0.25) then n.mat = p.bandMat or "amber" end
    end
    return n
  end)
end
local HIT = {rbox = hitRBox, box = hitBox, cylf = hitCylF, cylz = hitCylZ, sphere = hitSphere, rod = hitRod, dish = hitDish, ringz = hitRingZ,
             torus = hitTorus}

-- ── Station states (Design/StationStates.md) ────────────────────────────────────────────────────────────────────
-- DMG is the state being rendered, or nil (ships, and stations without states). It holds: state ("On", "Dark",
-- "Damaged", "Destroyed" or "PowerUp"), stage (0 intact, 1 to 5, 6 destroyed), frame (the state's own frame),
-- flicker (the second frame of a flickering stage), progress (PowerUp, 0 to 1), scale (damage size), breaches,
-- and zlo/zhi (the height range of the lights, for the order they wake in).
local DMG = nil

local function hash3(i, j, k)
  local h = (i * 73856093) ~ (j * 19349663) ~ (k * 83492791)
  h = (h ~ (h >> 13)) * 1274126177
  h = h ~ (h >> 16)
  return (h & 0xffff) / 65535
end
local function vnoise(x, y, z)
  local xi, yi, zi = math.floor(x), math.floor(y), math.floor(z)
  local fx, fy, fz = x - xi, y - yi, z - zi
  fx, fy, fz = fx * fx * (3 - 2 * fx), fy * fy * (3 - 2 * fy), fz * fz * (3 - 2 * fz)
  local function l(a, b, t) return a + (b - a) * t end
  local function h(i, j, k) return hash3(xi + i, yi + j, zi + k) end
  return l(l(l(h(0, 0, 0), h(1, 0, 0), fx), l(h(0, 1, 0), h(1, 1, 0), fx), fy),
           l(l(h(0, 0, 1), h(1, 0, 1), fx), l(h(0, 1, 1), h(1, 1, 1), fx), fy), fz)
end

local function materialOf(p)
  local mat = p[#p]
  if type(mat) ~= "string" then for j = #p, 1, -1 do if type(p[j]) == "string" and j > 1 then mat = p[j] break end end end
  return mat
end
-- Where a part stands, coarsely: a mast and the lamp on top of it share one key, so they share their fate.
local function partKey(p)
  local x, y = p[2], p[3]
  if type(x) == "table" then x, y = x[1], x[2] end
  return math.floor(x / 2), math.floor(y / 2)
end
local function zOf(p)
  local k = p[1]
  if k == "box" or k == "rbox" then return p[6] end
  if k == "cylz" then return p[5] end
  if k == "ringz" then return p[6] end
  if k == "sphere" then return p[4] end
  if k == "rod" then return math.min(p[4], p[7]) end
  if k == "dish" or k == "torus" then return p[2][3] end
  return 0
end

-- What gives light: lit windows, running lights, lamps, glowing vents and doors, and the glass and energy domes. A part
-- marked lit = false is paint and never goes out; light = true makes any part a light.
local LIGHT_MATS = {amber = true, glint = true, white = true, redlamp = true, hot = true, glass = true, energy = true, teal = true}
local COLD = {stripe = "station", amber = "unlit", glint = "unlit", white = "unlit", redlamp = "deadlamp", hot = "rust", yellow = "unlit", teal = "coldglass", green = "black"}
local function isLight(p)
  if p.lit == false then return false end
  return p.light or LIGHT_MATS[materialOf(p)] or false
end
local function wakeOf(p)
  if p.wake then return p.wake end
  local mat = materialOf(p)
  if mat == "redlamp" then return 0 end
  if mat == "glass" or mat == "energy" or mat == "hot" then return 0.85 end
  local span = math.max(1, DMG.zhi - DMG.zlo)
  return 0.2 + 0.55 * (zOf(p) - DMG.zlo) / span
end
-- Whether a light is on in the state being rendered.
local function lightOn(p)
  if not DMG or not isLight(p) then return true end
  local st = DMG.state
  if st == "On" then return true end
  if st == "Dark" then return p.darkBlink and DMG.frame == 1 or false end
  if st == "Destroyed" then return false end
  if st == "PowerUp" then return wakeOf(p) <= DMG.progress + 1e-6 end
  local kx, ky = partKey(p)
  local h = hash3(kx, ky, 7 + math.floor(zOf(p)))
  if DMG.stage >= 5 then return materialOf(p) == "redlamp" and not (DMG.flicker and h < 0.5) end
  local off = ({0, 0.12, 0.45, 0.8})[DMG.stage]
  if DMG.flicker then off = off + 0.25 end
  return h >= off
end

-- Lit windows in a grid on a part's walls (p.windows): whether the window with hash h, at height z, is lit. A few are dark
-- even when the station is working, and in a damaged stage they go out as its lights do.
local function windowLit(h, z)
  if h < 0.12 then return false end
  if not DMG or DMG.state == "On" then return true end
  if DMG.state == "Dark" or DMG.state == "Destroyed" then return false end
  if DMG.state == "PowerUp" then
    return 0.2 + 0.55 * (z - DMG.zlo) / math.max(1, DMG.zhi - DMG.zlo) <= DMG.progress + 1e-6
  end
  if DMG.stage >= 5 then return false end
  local off = ({0, 0.12, 0.45, 0.8})[DMG.stage] + (DMG.flicker and 0.25 or 0)
  return (h - 0.12) / 0.88 >= off
end

-- Fragile parts break off as the damage grows: thin rods (masts, struts), dishes, and the lamps on the masts.
local function isFragile(p)
  if p.fragile ~= nil then return p.fragile end
  if p[1] == "dish" then return true end
  if p[1] == "rod" then return p[8] < 0.9 end
  if p[1] == "sphere" then return p[5] <= 1.5 and materialOf(p) == "redlamp" end
  return false
end
local function survives(p)
  if not DMG or DMG.stage < 3 or not isFragile(p) then return true end
  if p[1] == "dish" and DMG.stage >= 4 then return false end
  local kx, ky = partKey(p)
  return hash3(kx, ky, 11) >= ({0, 0, 0.3, 0.55, 0.8, 1.01})[DMG.stage]
end

-- The damage at each breach, by stage: {scorch radius, hole radius, removal radius} in world units before DMG.scale.
-- A hole shows the dark interior and its girders; a removal takes the structure away, so the silhouette changes.
local WOUNDS = {
  {{8, 0, 0}},
  {{11, 2.4, 0}},
  {{13, 3.2, 0}, {9, 2.4, 0}},
  {{13, 0, 6}, {9, 3, 0}, {7, 2.2, 0}},
  {{15, 0, 9}, {12, 0, 6}, {10, 3.5, 0}, {8, 2.5, 0}, {8, 2.5, 0}},
  {{16, 0, 9}, {14, 0, 8}, {12, 0, 7}, {12, 0, 6}, {12, 0, 6}},
}
local function jag(q, k)
  return 0.7 + 0.6 * vnoise(q[1] * 0.45 + k * 17.3, q[2] * 0.45, q[3] * 0.45)
end
local function dist(q, b) return math.sqrt((q[1] - b[1]) ^ 2 + (q[2] - b[2]) ^ 2 + (q[3] - b[3]) ^ 2) end
-- Whether point q is inside a removal: the part is gone there.
local function removed(q)
  if not DMG or DMG.stage == 0 then return false end
  for k, w in ipairs(WOUNDS[DMG.stage]) do
    if w[3] > 0 and dist(q, DMG.breaches[k]) < w[3] * DMG.scale * jag(q, k) then return true end
  end
  return false
end
-- Whether point q is inside a part's solid, for the girders left standing in a removal. Thin shapes have none.
local function insideSolid(p, q)
  local k = p[1]
  if k == "box" or k == "rbox" then
    return q[1] >= p[2] and q[1] <= p[3] and q[2] >= p[4] and q[2] <= p[5] and q[3] >= p[6] and q[3] <= p[7]
  end
  if k == "cylz" then return (q[1] - p[2]) ^ 2 + (q[2] - p[3]) ^ 2 <= p[4] ^ 2 and q[3] >= p[5] and q[3] <= p[6] end
  if k == "ringz" then
    local d2 = (q[1] - p[2]) ^ 2 + (q[2] - p[3]) ^ 2
    return d2 >= p[4] ^ 2 and d2 <= p[5] ^ 2 and q[3] >= p[6] and q[3] <= p[7]
  end
  if k == "sphere" then return dist(q, {p[2], p[3], p[4]}) <= p[5] and (not p.zmin or q[3] >= p.zmin) end
  return false
end
local GIRDER = 5
local function near(v, w) local m = v - math.floor(v / GIRDER + 0.5) * GIRDER return math.abs(m) < w end
-- A hole's floor: a grid of girders on the surface, along whichever two axes the surface runs.
local function onLattice(q, w)
  local nx, ny, nz = near(q[1], w), near(q[2], w), near(q[3], w)
  return (nx and ny) or (ny and nz) or (nx and nz) or (nz and (nx or ny))
end
-- What stands of a part where it was torn away: girders along its outer shell, a cage of its old shape. A grid on each
-- wall of a box, posts and rings round a cylinder, and lines of latitude and longitude on a sphere.
local SHELL = 1.0
local function onCage(p, q)
  local k = p[1]
  if k == "box" or k == "rbox" then
    local d = {math.min(q[1] - p[2], p[3] - q[1]), math.min(q[2] - p[4], p[5] - q[2]), math.min(q[3] - p[6], p[7] - q[3])}
    local axis = (d[1] <= d[2] and d[1] <= d[3]) and 1 or ((d[2] <= d[3]) and 2 or 3)
    if d[axis] > SHELL then return false end
    for i = 1, 3 do if i ~= axis and near(q[i], 0.45) then return true end end
    return false
  end
  if k == "cylz" or k == "ringz" then
    local fc, rc = p[2], p[3]
    local rad = math.sqrt((q[1] - fc) ^ 2 + (q[2] - rc) ^ 2)
    local outer = (k == "cylz") and p[4] or p[5]
    if math.abs(rad - outer) > SHELL and (k == "cylz" or math.abs(rad - p[4]) > SHELL) then return false end
    local arc = math.atan(q[2] - rc, q[1] - fc) * rad
    return near(q[3], 0.45) or near(arc, 0.45)
  end
  if k == "sphere" then
    local c = {p[2], p[3], p[4]}
    local d = dist(q, c)
    if math.abs(d - p[5]) > SHELL then return false end
    local arc = math.atan(q[2] - c[2], q[1] - c[1]) * math.sqrt((q[1] - c[1]) ^ 2 + (q[2] - c[2]) ^ 2)
    return near(q[3], 0.45) or near(arc, 0.45)
  end
  return false
end
-- Below a removed surface, the first girder of the part's cage along the ray, if any: its t.
local function girderBelow(p, R, t)
  if not (p[1] == "box" or p[1] == "rbox" or p[1] == "cylz" or p[1] == "ringz" or p[1] == "sphere") then return nil end
  local entered = false
  for tt = t, t - 40, -0.25 do
    local q = {R.Qf + tt * R.Df, R.Qr + tt * R.Dr, tt}
    if insideSolid(p, q) then
      entered = true
      if removed(q) and onCage(p, q) then return tt end
    elseif entered then return nil end
  end
end
-- The damage at a surface point: "hole", "rim", "scorch", "singe" or nil.
local function woundAt(q)
  local st = DMG.stage
  if st == 0 then return nil end
  local mark
  for k, w in ipairs(WOUNDS[st]) do
    local d = dist(q, DMG.breaches[k])
    local j = jag(q, k)
    if w[2] > 0 and d < w[2] * DMG.scale * j then return "hole" end
    if (w[2] > 0 and d < w[2] * DMG.scale * j * 1.4) or (w[3] > 0 and d < w[3] * DMG.scale * j * 1.15) then mark = "rim"
    elseif mark ~= "rim" then
      -- Scorch is mottled: soot only in its core and in patches, a darker shade round it.
      local r = w[1] * DMG.scale * j
      local mottle = vnoise(q[1] * 0.7 + 31, q[2] * 0.7, q[3] * 0.7)
      if d < r * 0.4 and mottle > 0.35 then mark = "scorch"
      elseif d < r and mottle > 0.3 + 0.5 * d / r and mark ~= "scorch" then mark = "singe" end
    end
  end
  if st == 6 and not mark then
    local n = vnoise(q[1] * 0.3, q[2] * 0.3, q[3] * 0.3)
    mark = (n > 0.62) and "scorch" or "singe"
  end
  return mark
end

-- Renders one facing: colour, depth and part per pixel.
local function render(F, parts)
  local col, depth, part, normal = {}, {}, {}, {}
  local Df, Dr = F.hx + F.hy, F.rx + F.ry
  for py = 0, H - 1 do for px = 0, W - 1 do
    local u, v = px + 0.5 - OX, py + 0.5 - OY
    local X0, Y0 = v + u / 2, v - u / 2
    local sc = model.scale or 1
    local R = {Qf = (X0 * F.hx + Y0 * F.hy) / sc, Qr = (X0 * F.rx + Y0 * F.ry) / sc, Df = Df, Dr = Dr}
    local best, bn, bp, bpart, girder
    for i, p in ipairs(parts) do
      if not DMG or survives(p) then
        local t, n, hp = HIT[p[1]](p, R)
        local g = false
        if t and DMG and removed(hp) then
          t = girderBelow(p, R, t)
          if t then n, hp, g = {0, 0, 1}, {R.Qf + t * R.Df, R.Qr + t * R.Dr, t}, true end
        end
        if t and (not best or t > best) then best, bn, bp, bpart, girder = t, n, hp, i, g end
      end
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
      if bn.mat then rampName = bn.mat end
      -- A part's own paint: p.paint(x, y, z) names a material for that point, or nil to keep the part's.
      if p.paint then rampName = p.paint(bp[1], bp[2], bp[3]) or rampName end
      -- Windows: {cell along the wall, cell up, lit fraction along, lit fraction up, z0 =, z1 =, flicker = frame}.
      local wg = p.windows
      if wg and math.abs(bn[3]) < 0.5 and bp[3] >= (wg.z0 or -1e9) and bp[3] <= (wg.z1 or 1e9) then
        local along
        if p[1] == "cylz" or p[1] == "ringz" then
          along = math.atan(bp[2] - p[3], bp[1] - p[2]) * math.sqrt((bp[1] - p[2]) ^ 2 + (bp[2] - p[3]) ^ 2)
        else
          along = (math.abs(bn[1]) > math.abs(bn[2])) and bp[2] or bp[1]
        end
        local cs, cz = along / wg[1], (bp[3] - (wg.z0 or 0)) / wg[2]
        if cs - math.floor(cs) < wg[3] and cz - math.floor(cz) < wg[4] then
          local h = hash3(math.floor(cs), math.floor(cz), 3)
          if wg.flicker and hash3(math.floor(cs), math.floor(cz), 100 + wg.flicker) < 0.06 then h = 0 end
          if windowLit(h, bp[3]) then rampName = "amber"; idx = math.max(idx, 3) else rampName = "unlit" end
        end
      end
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
      if DMG then
        local base = materialOf(p)
        if not lightOn(p) then
          if base == "glass" or base == "energy" then
            rampName = (rampName == "teal") and "coldglass" or "dark"
            if rampName == "dark" then idx = math.min(idx, 3) end
          else
            rampName = COLD[rampName] or rampName
          end
        end
        if girder then
          rampName = "dark"; idx = ((math.floor(bp[3]) + math.floor(bp[1] + bp[2])) % 2 == 0) and 3 or 2
        else
          local w = woundAt(bp)
          if w == "hole" then
            rampName = onLattice(bp, 0.4) and "dark" or "black"; idx = (rampName == "dark") and 2 or 1
          elseif w == "rim" then rampName = "soot"; idx = math.min(idx, 2)
          elseif w == "scorch" and not LIGHT_MATS[base] then rampName = "soot"
          elseif w == "singe" then idx = math.max(1, idx - 1) end
        end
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
  -- model.backdrop(img, project, ctx, frame) paints what the model stands in front of, such as an asteroid, on its own
  -- layer under the station.
  local backLayer
  if model.backdrop then backLayer = spr:newLayer(); backLayer.name = "Backdrop" end
  local layer = spr:newLayer(); layer.name = "Station"
  local F = frame(FACINGS * 3 // 4 + 1) -- D49: forward is +X and right is +Y, so ship coordinates are world coordinates
  -- The frames: On is the model's own animation. With breaches, the other seven states follow, each a tag
  -- (Design/StationStates.md §3): Dark, Damaged1 to Damaged5 (stages 3 to 5 flicker over two frames) and Destroyed,
  -- then PowerUp if the model has one.
  local seq = {}
  local function push(tag, ctx, seconds) seq[#seq + 1] = {tag = tag, ctx = ctx, seconds = seconds} end
  for fr = 1, model.frames do push("On", {state = "On", stage = 0, frame = fr}, model.frameDurations and model.frameDurations[fr] or model.duration) end
  if model.breaches then
    assert(#model.breaches == 5, "a station with states has five breaches")
    for i, seconds in ipairs(model.darkFrames or {1.0}) do push("Dark", {state = "Dark", stage = 0, frame = i}, seconds) end
    for st = 1, 5 do
      if st >= 3 then
        push("Damaged" .. st, {state = "Damaged", stage = st, frame = 1}, 0.7)
        push("Damaged" .. st, {state = "Damaged", stage = st, frame = 2, flicker = true}, 0.09)
      else
        push("Damaged" .. st, {state = "Damaged", stage = st, frame = 1}, 1.0)
      end
    end
    push("Destroyed", {state = "Destroyed", stage = 6, frame = 1}, 1.0)
    local up = model.powerUp
    if up then
      for i = 1, up.frames do push("PowerUp", {state = "PowerUp", stage = 0, frame = i, progress = (i - 1) / (up.frames - 1)}, up.duration) end
    end
  end
  -- For review only: params.only names the tags to render (the first frame of each), to look at a change quickly.
  if P.only then
    local want, kept, seen = {}, {}, {}
    for name in P.only:gmatch("[^,]+") do want[name] = true end
    for _, item in ipairs(seq) do
      if want[item.tag] and not seen[item.tag] then kept[#kept + 1] = item; seen[item.tag] = true end
    end
    seq = kept
  end
  -- The height range of the lights, for the order PowerUp wakes them in.
  local zlo, zhi = math.huge, -math.huge
  DMG = {state = "On", stage = 0, zlo = 0, zhi = 1}
  for _, p in ipairs(model.parts(1, seq[1].ctx)) do
    if isLight(p) then zlo = math.min(zlo, zOf(p)); zhi = math.max(zhi, zOf(p)) end
  end
  if zlo > zhi then zlo, zhi = 0, 1 end
  -- How big the damage is: a one-tile building takes smaller wounds than the scale of the rest would give it.
  local scale = model.damageScale or ((model.a + model.b <= 2) and 0.45 or math.max(0.7, (model.a + model.b) / 8))
  for fr, item in ipairs(seq) do
    if fr > 1 then spr:newFrame() end
    local fill = Image(W, H, ColorMode.RGB); fill:clear(hex("#000000"))
    spr:newCel(spr.layers[1], fr, fill, Point(0, 0))
    local ctx = item.ctx
    DMG = {state = ctx.state, stage = ctx.stage, frame = ctx.frame, flicker = ctx.flicker, progress = ctx.progress,
           scale = scale, breaches = model.breaches, zlo = zlo, zhi = zhi}
    local modelFrame = (ctx.state == "On") and ctx.frame or 1
    local img = render(F, model.parts(modelFrame, ctx))
    spr:newCel(layer, fr, img, Point(0, 0))
    if backLayer then
      local back = Image(W, H, ColorMode.RGB)
      model.backdrop(back, project, ctx, modelFrame)
      spr:newCel(backLayer, fr, back, Point(0, 0))
    end
    spr.frames[fr].duration = item.seconds
  end
  DMG = nil
  if model.breaches then
    local first = 1
    for fr = 2, #seq + 1 do
      if fr > #seq or seq[fr].tag ~= seq[first].tag then
        local tag = spr:newTag(first, fr - 1)
        tag.name = seq[first].tag
        first = fr
      end
    end
    -- The breach points, where the game puts the damage overlays: 1 x 1 slices at their place on screen.
    for k, b in ipairs(model.breaches) do
      local sx, sy = project(b[1], b[2], b[3])
      local sl = spr:newSlice(Rectangle(math.floor(sx), math.floor(sy), 1, 1))
      sl.name = "Breach_" .. k
    end
  end
  local sl = spr:newSlice(Rectangle(model.pad, model.up, 16 * (model.a + model.b), 8 * (model.a + model.b)))
  sl.name = string.format("Footprint_%dx%d", model.a, model.b)
  spr:saveAs(P.out)
  print("saved station", #seq, "frames", W, H)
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
