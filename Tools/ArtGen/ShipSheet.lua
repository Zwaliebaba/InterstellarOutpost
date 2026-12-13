-- Contact sheet: per file one row of Idle_D<n> composites (and an engine-loop frame of the first), scaled.
-- params: files ("|"), dirs ("1,3,7,11"), scale, out
local dirs = {}
for d in app.params.dirs:gmatch("%d+") do dirs[#dirs + 1] = tonumber(d) end
local scale = tonumber(app.params.scale)
local rows = {}
local CW, CH = 0, 0
for path in app.params.files:gmatch("[^|]+") do
  local spr = Sprite{ fromFile = path }
  local row = {}
  local function comp(fn)
    local img = Image(spr.width, spr.height, ColorMode.RGB)
    for _, l in ipairs(spr.layers) do
      if l.name ~= "BG" and l.isVisible then local c = l:cel(fn); if c then img:drawImage(c.image, c.position) end end
    end
    local b = img:shrinkBounds()
    local out = Image(b.width, b.height, ColorMode.RGB); out:drawImage(img, Point(-b.x, -b.y))
    return out
  end
  for _, d in ipairs(dirs) do
    for _, t in ipairs(spr.tags) do
      if t.name == "Engine_D" .. d .. "_Loop" then
        local img = comp(t.fromFrame.frameNumber + 2)
        row[#row + 1] = img; CW = math.max(CW, img.width); CH = math.max(CH, img.height)
      end
    end
  end
  rows[#rows + 1] = row
  spr:close()
end
CW, CH = CW + 4, CH + 4
local sheet = Image(CW * #dirs, CH * #rows, ColorMode.RGB)
sheet:clear(app.pixelColor.rgba(9, 10, 20, 255))
for r, row in ipairs(rows) do for c, img in ipairs(row) do
  sheet:drawImage(img, Point((c - 1) * CW + (CW - img.width) // 2, (r - 1) * CH + (CH - img.height) // 2))
end end
sheet:resize(sheet.width * scale, sheet.height * scale)
sheet:saveAs(app.params.out)
