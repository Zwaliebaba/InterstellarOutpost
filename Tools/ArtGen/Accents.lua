-- Station accents from the starbase mockup: amber lit windows (recolours and new window strips) and red beacon masts.
-- param: dir (folder of the station files, changed in place).
local dir = app.params["dir"]
local rgb = app.pixelColor.rgba
local function hex(s) return rgb(tonumber(s:sub(2, 3), 16), tonumber(s:sub(4, 5), 16), tonumber(s:sub(6, 7), 16), 255) end
local AMBER_LIT, AMBER, AMBER_DARK = hex("#e8c170"), hex("#de9e41"), hex("#be772b")
local MAST, MAST_FOOT, RED, RED_HALO = hex("#577277"), hex("#202e37"), hex("#cf573c"), hex("#a53030")

-- recolor: {from, to, region {x, y, w, h} or nil}; strips: {x, y, panes, "down" (lit left face) or "up" (right face)};
-- beacons: {x, baseY, height, "back" (behind the station, above the deck) or "front"}.
local SPECS = {
  ["Orbital-Spacestation"] = { beacons = {{5, 38, 9, "back"}} },
  ["Orbital-Shipyard1"] = { beacons = {{80, 66, 9, "back"}} },
  ["Orbital-Starbase"] = { beacons = {{6, 92, 16, "back"}, {186, 92, 16, "back"}} },
  ["Orbital-Biosphere"] = { beacons = {{5, 45, 9, "back"}} },
  ["Orbital-City"] = { beacons = {{58, 54, 9, "back"}} },
  ["Orbital-Depot"] = { beacons = {{5, 40, 9, "back"}} },
  ["Orbital-Refinery"] = { beacons = {{58, 45, 9, "back"}} },
  ["Orbital-Unknown"] = { beacons = {{5, 40, 9, "back"}} },
  ["Orbital-Shipyard"] = {
    recolor = {{"#ebede9", "#e8c170"}},
    beacons = {{58, 42, 9, "back"}},
  },
  ["Structure-FOB"] = {
    recolor = {{"#c7cfcc", "#e8c170", {14, 26, 34, 14}}},
    beacons = {{5, 39, 9, "back"}},
  },
  ["Structure-Fusionreactor"] = {
    recolor = {{"#e7d5b3", "#e8c170"}, {"#ebede9", "#de9e41", {36, 39, 28, 14}}},
  },
  ["Structure-Mine"] = { beacons = {{82, 47, 9, "back"}} },
  ["Structure-PowerPlant"] = {
    recolor = {{"#e7d5b3", "#e8c170"}, {"#d7b594", "#de9e41"}},
  },
  ["Structure-PowerStation"] = {
    recolor = {{"#e7d5b3", "#e8c170"}, {"#d7b594", "#de9e41"}},
    strips = {{110, 96, 4, "up"}, {64, 112, 5, "down"}},
    beacons = {{154, 96, 14, "back"}, {6, 96, 14, "back"}},
  },
}

local function layerAbove(spr, name, index)
  local l = spr:newLayer()
  l.name = name
  l.stackIndex = index
  return l
end

for name, spec in pairs(SPECS) do
  local path = dir .. "/" .. name .. ".aseprite"
  if not app.fs.isFile(path) then goto continue end
  do
  local spr = Sprite{ fromFile = path }
  app.activeSprite = spr
  local W, H = spr.width, spr.height
  local changed = 0
  -- Recolours, on every cel of every drawn layer except the backdrop and the deck.
  for _, rc in ipairs(spec.recolor or {}) do
    local from, to, r = hex(rc[1]), hex(rc[2]), rc[3]
    for _, l in ipairs(spr.layers) do
      if not l.isGroup and l.name ~= "BG" and l.name ~= "Deck" then
        for _, cel in ipairs(l.cels) do
          local img = cel.image:clone()
          local px, py = cel.position.x, cel.position.y
          local n = 0
          for y = 0, img.height - 1 do for x = 0, img.width - 1 do
            local sx, sy = x + px, y + py
            if img:getPixel(x, y) == from and (not r or (sx >= r[1] and sx < r[1] + r[3] and sy >= r[2] and sy < r[2] + r[4])) then
              img:drawPixel(x, y, to); n = n + 1
            end
          end end
          if n > 0 then cel.image = img; changed = changed + n end
        end
      end
    end
  end
  -- New window strips and front beacons on a top layer; back beacons on a layer just above the deck.
  local top = Image(W, H, ColorMode.RGB)
  local back = Image(W, H, ColorMode.RGB)
  local anyTop, anyBack = false, false
  for _, s in ipairs(spec.strips or {}) do
    local x, y, panes, dirn = s[1], s[2], s[3], s[4]
    local step = dirn == "down" and 2 or -2
    for k = 0, panes - 1 do
      local wx, wy = x + 4 * k, y + step * k
      top:drawPixel(wx, wy, AMBER_LIT); top:drawPixel(wx + 1, wy, AMBER_LIT)
      top:drawPixel(wx, wy + 1, AMBER); top:drawPixel(wx + 1, wy + 1, AMBER)
    end
    anyTop = true
  end
  for _, bc in ipairs(spec.beacons or {}) do
    local x, baseY, height, where = bc[1], bc[2], bc[3], bc[4]
    local img = where == "front" and top or back
    img:drawPixel(x - 1, baseY, MAST_FOOT); img:drawPixel(x, baseY, MAST_FOOT); img:drawPixel(x + 1, baseY, MAST_FOOT)
    for i = 1, height - 1 do img:drawPixel(x, baseY - i, MAST) end
    local t = baseY - height
    img:drawPixel(x, t, RED)
    img:drawPixel(x - 1, t, RED_HALO); img:drawPixel(x + 1, t, RED_HALO); img:drawPixel(x, t - 1, RED_HALO)
    if where == "front" then anyTop = true else anyBack = true end
  end
  if anyBack then
    local deckIndex = 2
    for i, l in ipairs(spr.layers) do if l.name == "Deck" then deckIndex = l.stackIndex end end
    local l = layerAbove(spr, "Beacons", deckIndex + 1)
    for _, fr in ipairs(spr.frames) do spr:newCel(l, fr.frameNumber, back, Point(0, 0)) end
  end
  if anyTop then
    local l = layerAbove(spr, "Lights", #spr.layers + 1)
    for _, fr in ipairs(spr.frames) do spr:newCel(l, fr.frameNumber, top, Point(0, 0)) end
  end
  spr:saveAs(path)
  print(name, "recoloured px:", changed, "strips:", #(spec.strips or {}), "beacons:", #(spec.beacons or {}))
  spr:close()
  end
  ::continue::
end
