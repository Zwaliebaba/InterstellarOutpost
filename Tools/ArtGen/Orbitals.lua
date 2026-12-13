-- The remaining orbitals, towards the starbase mockup: warm ring segments, amber windows and lights, red beacons,
-- and the Aerostat taken out of its sky. param: dir (files changed in place).
local dir = app.params["dir"]
local pc = app.pixelColor
local function hex(s) return pc.rgba(tonumber(s:sub(2, 3), 16), tonumber(s:sub(4, 5), 16), tonumber(s:sub(6, 7), 16), 255) end
local RED, RED_HALO, MAST, AMBER, AMBER_LIT = hex("#cf573c"), hex("#a53030"), hex("#577277"), hex("#de9e41"), hex("#e8c170")

local SPECS = {
  ["Orbital-PlasmaAccelerator"] = {
    -- Around the ring's centre: an amber band every 30 degrees, 9 wide, with a dark gap behind it.
    segments = {cx = 32, cy = 27, squash = 0.45, rmin = 9, period = 40, width = 13, gap = 0,
                map = {["#ebede9"] = "#e8c170", ["#c7cfcc"] = "#e8c170", ["#a8b5b2"] = "#de9e41", ["#819796"] = "#be772b"}},
  },
  ["Orbital-Tradeport"] = {
    recolor = {{"#d7b594", "#de9e41"}, {"#e7d5b3", "#e8c170"}},
    tops = {{x = 31, mast = 4, color = "red"}},
  },
  ["Orbital-Satellite"] = { tops = {{x = 32, mast = 3, color = "red"}} },
  ["Orbital-Defenseplatform1"] = { tops = {{x = 31, mast = 3, color = "red"}} },
  ["Orbital-Colony"] = {
    recolor = {{"#e7d5b3", "#e8c170"}, {"#c09473", "#de9e41"}, {"#d7b594", "#de9e41"}},
    tops = {{x = 34, mast = 4, color = "red", frames = {1, 20}}},
  },
  ["Orbital-Construction"] = {
    tops = {{x = 38, mast = 5, color = "red"}, {x = 52, mast = 0, color = "amber"}, {x = 70, mast = 0, color = "amber"},
            {x = 25, mast = 0, color = "amber"}},
  },
  ["Orbital-Shipyard3"] = {
    tops = {{x = 10, mast = 2, color = "red"}, {x = 57, mast = 0, color = "red"}, {x = 24, mast = 0, color = "amber"},
            {x = 41, mast = 0, color = "amber"}},
  },
  ["Orbital-Aerostat"] = {
    delete = {"Layer 2", "Layer 7"},
    every = {layer = "Layer 4", color = "#577277", step = 4, to = "#de9e41"},
    tops = {{x = 31, mast = 4, color = "red"}},
    floating = "Footprint_1x1",
  },
}

local function composite(spr, f)
  local img = Image(spr.width, spr.height, ColorMode.RGB)
  for _, l in ipairs(spr.layers) do
    if not l.isGroup and l.isVisible and l.name ~= "BG" then local c = l:cel(f); if c then img:drawImage(c.image, c.position, 255, BlendMode.NORMAL) end end
  end
  return img
end

local function eachCel(spr, fn)
  for _, l in ipairs(spr.layers) do
    if not l.isGroup and l.name ~= "BG" and l.name ~= "Deck" then
      for _, cel in ipairs(l.cels) do
        local W, H = spr.width, spr.height
        local img = Image(W, H, ColorMode.RGB)
        img:drawImage(cel.image, cel.position)
        if fn(l, cel, img) then cel.image = img; cel.position = Point(0, 0) end
      end
    end
  end
end

for name, spec in pairs(SPECS) do
  if app.params["only"] and app.params["only"] ~= name then goto skip end
  do
  local path = dir .. "/" .. name .. ".aseprite"
  local spr = Sprite{ fromFile = path }
  app.activeSprite = spr
  local W, H = spr.width, spr.height
  local count = 0

  for _, n in ipairs(spec.delete or {}) do
    for _, l in ipairs(spr.layers) do if l.name == n then spr:deleteLayer(l); break end end
  end

  if spec.recolor then
    local map = {}
    for _, rc in ipairs(spec.recolor) do map[hex(rc[1])] = hex(rc[2]) end
    eachCel(spr, function(_, _, img)
      local any = false
      for y = 0, H - 1 do for x = 0, W - 1 do
        local to = map[img:getPixel(x, y)]
        if to then img:drawPixel(x, y, to); any = true; count = count + 1 end
      end end
      return any
    end)
  end

  if spec.segments then
    local s = spec.segments
    local map = {}
    for k, v in pairs(s.map) do map[hex(k)] = hex(v) end
    local GAP = hex("#202e37")
    eachCel(spr, function(_, _, img)
      local any = false
      for y = 0, H - 1 do for x = 0, W - 1 do
        local v = img:getPixel(x, y)
        if pc.rgbaA(v) > 0 then
          local dx, dy = x + 0.5 - s.cx, (y + 0.5 - s.cy) / s.squash
          if dx * dx + dy * dy >= s.rmin * s.rmin then
            local a = math.deg(math.atan(dy, dx)) % s.period
            if a < s.width and map[v] then img:drawPixel(x, y, map[v]); any = true; count = count + 1
            elseif a >= s.width and a < s.width + s.gap and map[v] then img:drawPixel(x, y, GAP); any = true end
          end
        end
      end end
      return any
    end)
  end

  if spec.every then
    local e = spec.every
    for _, l in ipairs(spr.layers) do
      if l.name == e.layer then
        for _, cel in ipairs(l.cels) do
          local img = Image(W, H, ColorMode.RGB); img:drawImage(cel.image, cel.position)
          for y = 0, H - 1 do for x = 0, W - 1 do
            if img:getPixel(x, y) == hex(e.color) and x % e.step == 0 then img:drawPixel(x, y, hex(e.to)); count = count + 1 end
          end end
          cel.image = img; cel.position = Point(0, 0)
        end
      end
    end
  end

  -- Lights on the highest drawn pixel of a column, found frame by frame, on a top "Lights" layer.
  if spec.tops then
    local lights = spr:newLayer(); lights.name = "Lights"
    for _, fr in ipairs(spr.frames) do
      local f = fr.frameNumber
      local img = Image(W, H, ColorMode.RGB)
      local comp = composite(spr, f)
      for _, t in ipairs(spec.tops) do
        if not t.frames or (f >= t.frames[1] and f <= t.frames[2]) then
          local top
          for y = 0, H - 1 do if pc.rgbaA(comp:getPixel(t.x, y)) > 0 then top = y; break end end
          if top then
            for i = 1, t.mast do img:drawPixel(t.x, top - i, MAST) end
            local ty = top - t.mast - 1
            if ty >= 1 then
              if t.color == "red" then
                img:drawPixel(t.x, ty, RED)
                img:drawPixel(t.x - 1, ty, RED_HALO); img:drawPixel(t.x + 1, ty, RED_HALO); img:drawPixel(t.x, ty - 1, RED_HALO)
              else
                img:drawPixel(t.x, ty, AMBER_LIT); img:drawPixel(t.x, ty + 1, AMBER)
              end
            end
          end
        end
      end
      spr:newCel(lights, f, img, Point(0, 0))
    end
  end

  -- A floating station's footprint: the diamond under its middle, bottom corner on the lowest pixel.
  if spec.floating then
    local lowest, minX, maxX = 0, W, 0
    for _, fr in ipairs(spr.frames) do
      local comp = composite(spr, fr.frameNumber)
      for y = 0, H - 1 do for x = 0, W - 1 do
        if pc.rgbaA(comp:getPixel(x, y)) > 0 then lowest = math.max(lowest, y); minX = math.min(minX, x); maxX = math.max(maxX, x) end
      end end
    end
    local a, b = spec.floating:match("Footprint_(%d+)x(%d+)")
    local w, h = 16 * (a + b), 8 * (a + b)
    local mid = (minX + maxX + 1) // 2
    local s = spr:newSlice(Rectangle(mid - w // 2, lowest - h + 1, w, h))
    s.name = spec.floating
    print(name, "footprint", mid - w // 2, lowest - h + 1)
  end

  spr:saveAs(path)
  print(name, "recoloured", count)
  spr:close()
  end
  ::skip::
end
