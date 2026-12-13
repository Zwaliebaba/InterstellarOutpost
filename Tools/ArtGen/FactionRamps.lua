-- Faction ramp proposal: each ramp replaces the hull's four grey steps; outline, highlight, stripe and glow stay.
-- Renders one row per ramp: a swatch, then Idle facings of the Frigate and the Battleship. params: art, out.
local pc = app.pixelColor
local function hex(s) return pc.rgba(tonumber(s:sub(2, 3), 16), tonumber(s:sub(4, 5), 16), tonumber(s:sub(6, 7), 16), 255) end
local HULL = {"#394a50", "#819796", "#a8b5b2", "#c7cfcc"}
local RAMPS = {
  {"Grey", {"#394a50", "#819796", "#a8b5b2", "#c7cfcc"}},
  {"Navy", {"#172038", "#253a5e", "#3c5e8b", "#4f8fba"}},
  {"Cyan", {"#3c5e8b", "#4f8fba", "#73bed3", "#a4dddb"}},
  {"Green", {"#19332d", "#25562e", "#468232", "#75a743"}},
  {"Brown", {"#341c27", "#4d2b32", "#7a4841", "#ad7757"}},
  {"Red", {"#411d31", "#752438", "#a53030", "#cf573c"}},
  {"Purple", {"#1e1d39", "#402751", "#7a367b", "#a23e8c"}},
  {"Pink", {"#7a367b", "#a23e8c", "#c65197", "#df84a5"}},
}
local SHIPS = {
  {"Spaceships/Spaceship-Frigate", {"Idle_D1", "Idle_D5", "Idle_D9", "Idle_D13"}},
  {"Spaceships/Spaceship-Battleship", {"Idle_D3", "Idle_D11"}},
}
local function composite(spr, f)
  local img = Image(spr.width, spr.height, ColorMode.RGB)
  for _, l in ipairs(spr.layers) do
    if not l.isGroup and l.isVisible and l.name ~= "BG" then local c = l:cel(f); if c then img:drawImage(c.image, c.position, 255, BlendMode.NORMAL) end end
  end
  return img
end
-- Collect the facings once, cropped to their drawn bounds.
local tiles = {}
for _, s in ipairs(SHIPS) do
  local spr = Sprite{ fromFile = app.params["art"] .. "/" .. s[1] .. ".aseprite" }
  for _, tagName in ipairs(s[2]) do
    for _, t in ipairs(spr.tags) do
      if t.name == tagName then
        local img = composite(spr, t.fromFrame.frameNumber)
        local b = img:shrinkBounds()
        local crop = Image(b.width, b.height, ColorMode.RGB)
        crop:drawImage(img, Point(-b.x, -b.y))
        tiles[#tiles + 1] = crop
      end
    end
  end
  spr:close()
end
local CELLW, CELLH, SW = 0, 0, 20
for _, t in ipairs(tiles) do CELLW = math.max(CELLW, t.width + 6); CELLH = math.max(CELLH, t.height + 6) end
local W, H = SW + 8 + CELLW * #tiles, CELLH * #RAMPS
local sheet = Image(W, H, ColorMode.RGB)
sheet:clear(hex("#090a14"))
for r, ramp in ipairs(RAMPS) do
  local map = {}
  for i, g in ipairs(HULL) do map[hex(g)] = hex(ramp[2][i]) end
  local y0 = (r - 1) * CELLH
  for i, c in ipairs(ramp[2]) do
    for y = 0, 4 do for x = 0, SW - 1 do sheet:drawPixel(4 + x, y0 + 6 + (i - 1) * 6 + y, hex(c)) end end
  end
  for k, t in ipairs(tiles) do
    local img = t:clone()
    for y = 0, img.height - 1 do for x = 0, img.width - 1 do
      local to = map[img:getPixel(x, y)]
      if to then img:drawPixel(x, y, to) end
    end end
    sheet:drawImage(img, Point(SW + 8 + (k - 1) * CELLW + (CELLW - t.width) // 2, y0 + (CELLH - t.height) // 2))
  end
  print(r, ramp[1], table.concat(ramp[2], " "))
end
sheet:resize(W * 3, H * 3)
sheet:saveAs(app.params["out"])
