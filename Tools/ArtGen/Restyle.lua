-- Restyles a ship file towards the starbase mockup: a lighter grey hull, an orange stripe along each facing's spine,
-- and a longer blue engine glow.
-- params: f (input), out (output, or "" for a preview only), map (A or B), stripe (0/1), lift (px the stripe sits
--         above the Engine-Gun line), trail (extra glow px), preview (png path: Idle and a Loop frame of some facings).
local P = app.params
local spr = Sprite{ fromFile = P["f"] }
app.activeSprite = spr
local pc = app.pixelColor
local function hex(s) return pc.rgba(tonumber(s:sub(2, 3), 16), tonumber(s:sub(4, 5), 16), tonumber(s:sub(6, 7), 16), 255) end

local MAPS = {
  N = {},
  A = {["#202e37"] = "#394a50", ["#394a50"] = "#577277", ["#577277"] = "#819796", ["#819796"] = "#a8b5b2",
       ["#a8b5b2"] = "#c7cfcc", ["#c7cfcc"] = "#ebede9"},
  B = {["#202e37"] = "#394a50", ["#394a50"] = "#819796", ["#577277"] = "#a8b5b2", ["#819796"] = "#c7cfcc",
       ["#a8b5b2"] = "#ebede9", ["#c7cfcc"] = "#ebede9"},
  C = {["#202e37"] = "#394a50", ["#394a50"] = "#819796", ["#577277"] = "#a8b5b2", ["#819796"] = "#c7cfcc",
       ["#a8b5b2"] = "#c7cfcc", ["#c7cfcc"] = "#ebede9"},
}
local map = {}
for k, v in pairs(MAPS[P["map"] or "A"]) do map[hex(k)] = hex(v) end
-- Old grey step of each colour, 0 = #151d28 ... 7 = #ebede9: the stripe picks its shade from it.
local STEP = {}
for i, c in ipairs({"#151d28", "#202e37", "#394a50", "#577277", "#819796", "#a8b5b2", "#c7cfcc", "#ebede9"}) do STEP[hex(c)] = i - 1 end
local GLOW = {}
for _, c in ipairs({"#73bed3", "#a4dddb", "#3c5e8b", "#253a5e", "#4f8fba"}) do GLOW[hex(c)] = true end
local STRIPE_LIT, STRIPE, STRIPE_DARK = hex("#e8c170"), hex("#de9e41"), hex("#be772b")
local TRAIL = {hex("#4f8fba"), hex("#3c5e8b"), hex("#253a5e"), hex("#172038")}

-- Frame -> direction, from the tags.
local dirOf = {}
for _, tag in ipairs(spr.tags) do
  local d = tag.name:match("_D(%d+)")
  if d then for f = tag.fromFrame.frameNumber, tag.toFrame.frameNumber do dirOf[f] = tonumber(d) end end
end
local point = {}
for _, s in ipairs(spr.slices) do
  local kind, d = s.name:match("^(%a+)_D(%d+)$")
  if kind then point[kind .. d] = {s.bounds.x + 0.5, s.bounds.y + 0.5} end
end

local stripe = P["stripe"] == "1"
local lift = tonumber(P["lift"] or "0")
local trail = tonumber(P["trail"] or "0")

-- Per frame, the stripe band: points within 0.8 px of the lifted Engine->Gun line, between 30% and 75% of the way.
local function inBand(d, x, y)
  local e, g = point["Engine" .. d], point["Gun" .. d]
  if not e or not g then return false end
  local ex, ey, gx, gy = e[1], e[2] - lift, g[1], g[2] - lift
  local dx, dy = gx - ex, gy - ey
  local len2 = dx * dx + dy * dy
  local t = ((x + 0.5 - ex) * dx + (y + 0.5 - ey) * dy) / len2
  if t < 0.30 or t > 0.75 then return false end
  local cx, cy = ex + t * dx, ey + t * dy
  local ddx, ddy = x + 0.5 - cx, y + 0.5 - cy
  return ddx * ddx + ddy * ddy <= 0.8 * 0.8
end

local W, H = spr.width, spr.height
for _, l in ipairs(spr.layers) do
  if not l.isGroup and l.name ~= "BG" then
    for _, cel in ipairs(l.cels) do
      local f = cel.frameNumber
      local d = dirOf[f]
      -- Work on a full-canvas copy so the trail can grow outside the cel's old bounds.
      local src = Image(W, H, ColorMode.RGB)
      src:drawImage(cel.image, cel.position)
      local img = src:clone()
      local hasGlow = false
      for y = 0, H - 1 do for x = 0, W - 1 do
        local v = src:getPixel(x, y)
        if pc.rgbaA(v) > 0 then
          if GLOW[v] then hasGlow = true end
          local step = STEP[v]
          if stripe and d and step and step >= 2 and inBand(d, x, y) then
            img:drawPixel(x, y, step >= 6 and STRIPE_LIT or (step >= 4 and STRIPE or STRIPE_DARK))
          elseif map[v] then
            img:drawPixel(x, y, map[v])
          end
        end
      end end
      -- Trail: behind each glow pixel, along the facing's reverse (Gun->Engine), fading over `trail` px.
      if trail > 0 and hasGlow and d and point["Engine" .. d] and point["Gun" .. d] then
        local e, g = point["Engine" .. d], point["Gun" .. d]
        local bx, by = e[1] - g[1], e[2] - g[2]
        local n = math.sqrt(bx * bx + by * by); bx, by = bx / n, by / n
        local add = Image(W, H, ColorMode.RGB)
        for y = 0, H - 1 do for x = 0, W - 1 do
          if GLOW[src:getPixel(x, y)] then
            for k = 1, trail do
              local tx, ty = math.floor(x + 0.5 + bx * k), math.floor(y + 0.5 + by * k)
              if tx >= 0 and ty >= 0 and tx < W and ty < H and pc.rgbaA(src:getPixel(tx, ty)) == 0 then
                local shade = TRAIL[math.min(#TRAIL, 1 + math.floor((k - 1) * #TRAIL / trail))]
                local cur = add:getPixel(tx, ty)
                -- Keep the brighter of two trails crossing (lower index in TRAIL is brighter).
                local keep = true
                for i, c in ipairs(TRAIL) do if cur == c then keep = false; for j = 1, i - 1 do if TRAIL[j] == shade then keep = true end end end end
                if keep then add:drawPixel(tx, ty, shade) end
              end
            end
          end
        end end
        for y = 0, H - 1 do for x = 0, W - 1 do
          local v = add:getPixel(x, y)
          if pc.rgbaA(v) > 0 and pc.rgbaA(img:getPixel(x, y)) == 0 then img:drawPixel(x, y, v) end
        end end
      end
      cel.image = img
      cel.position = Point(0, 0)
    end
  end
end

-- Hull layers above glow layers would hide the trail; trails were added only on empty pixels of their own layer, so
-- they may sit under another layer's hull, which is correct (the hull is in front of its own glow).

if P["preview"] and P["preview"] ~= "" then
  local frames = {}
  for fs in (P["frames"] or ""):gmatch("[^,]+") do
    local tagName, plus = fs:match("^([%w_]+)%+?(%d*)$")
    local f = tonumber(fs)
    if not f then
      for _, tag in ipairs(spr.tags) do if tag.name == tagName then f = tag.fromFrame.frameNumber + (tonumber(plus) or 0) end end
    end
    if f then frames[#frames + 1] = f end
  end
  local sheet = Image(W * #frames, H, ColorMode.RGB)
  sheet:clear(hex("#090a14"))
  for i, f in ipairs(frames) do
    local img = Image(W, H, ColorMode.RGB)
    for _, l in ipairs(spr.layers) do
      if not l.isGroup and l.isVisible and l.name ~= "BG" then local c = l:cel(f); if c then img:drawImage(c.image, c.position, 255, BlendMode.NORMAL) end end
    end
    sheet:drawImage(img, Point((i - 1) * W, 0))
  end
  sheet:resize(sheet.width * 3, sheet.height * 3)
  sheet:saveAs(P["preview"])
end
if P["out"] and P["out"] ~= "" then spr:saveAs(P["out"]) end
