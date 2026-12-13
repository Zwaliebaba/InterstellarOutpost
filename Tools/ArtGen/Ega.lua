-- The standard palette is EGA's 64 colours: each of R, G and B is 00, 55, AA or FF (Design.md, "Palette";
-- ADR-028). APOLLO_TO_EGA is how the Apollo art was converted, one Apollo colour to one EGA colour, chosen by hand so
-- that shading ramps keep their order, each faction ramp keeps four distinct steps, and the four hull steps the faction
-- recolour swaps (#555555 #55aaaa #aaaaaa #aaffff) come from the hull greys and nothing else.
-- As a script: params f (an .aseprite file) or dir (a folder, recursively), converted in place. Every cel of every
-- layer is remapped (an indexed sprite's palette entries instead); a colour that is neither Apollo nor EGA is rounded
-- to the nearest EGA level per channel and reported. An RGB sprite's palette becomes the 64 EGA colours.
local APOLLO_TO_EGA = {
  ["#090a14"] = "#000000",
  ["#10141f"] = "#000000",
  ["#151d28"] = "#000000",
  ["#202e37"] = "#000055",
  ["#394a50"] = "#555555",
  ["#577277"] = "#555555",
  ["#819796"] = "#55aaaa",
  ["#a8b5b2"] = "#aaaaaa",
  ["#c7cfcc"] = "#aaffff",
  ["#ebede9"] = "#ffffff",
  ["#172038"] = "#000055",
  ["#253a5e"] = "#0000aa",
  ["#3c5e8b"] = "#0055aa",
  ["#4f8fba"] = "#0055ff",
  ["#73bed3"] = "#55aaff",
  ["#a4dddb"] = "#55ffff",
  ["#19332d"] = "#005500",
  ["#25562e"] = "#00aa00",
  ["#468232"] = "#55aa55",
  ["#75a743"] = "#55ff55",
  ["#a8ca58"] = "#aaff55",
  ["#d0da91"] = "#aaffaa",
  ["#341c27"] = "#550055",
  ["#4d2b32"] = "#550000",
  ["#7a4841"] = "#aa5500",
  ["#ad7757"] = "#ffaa55",
  ["#c09473"] = "#aaaa55",
  ["#d7b594"] = "#ffaa55",
  ["#e7d5b3"] = "#ffffaa",
  ["#602c2c"] = "#550000",
  ["#884b2b"] = "#aa5500",
  ["#be772b"] = "#ff5500",
  ["#de9e41"] = "#ffaa00",
  ["#e8c170"] = "#ffaa55",
  ["#da863e"] = "#ff5500",
  ["#241527"] = "#000000",
  ["#411d31"] = "#550000",
  ["#752438"] = "#aa0000",
  ["#a53030"] = "#ff0000",
  ["#cf573c"] = "#ff5555",
  ["#1e1d39"] = "#000055",
  ["#402751"] = "#550055",
  ["#7a367b"] = "#aa00aa",
  ["#a23e8c"] = "#aa55aa",
  ["#c65197"] = "#ff55aa",
  ["#df84a5"] = "#ffaaff",
}
local M = {APOLLO_TO_EGA = APOLLO_TO_EGA}
local LEVELS = {0, 0x55, 0xAA, 0xFF}
local function level(v) local best = 0 for _, l in ipairs(LEVELS) do if math.abs(v - l) < math.abs(v - best) then best = l end end return best end
function M.isEga(r, g, b) return r % 0x55 == 0 and g % 0x55 == 0 and b % 0x55 == 0 end
-- The EGA colour for r, g, b: the table's for an Apollo colour, itself for an EGA one, else rounded (and flagged).
function M.map(r, g, b)
  if M.isEga(r, g, b) then return r, g, b, false end
  local to = APOLLO_TO_EGA[string.format("#%02x%02x%02x", r, g, b)]
  if to then return tonumber(to:sub(2, 3), 16), tonumber(to:sub(4, 5), 16), tonumber(to:sub(6, 7), 16), false end
  return level(r), level(g), level(b), true
end

local P = app and app.params or {}
if not (P.f or P.dir) then return M end
local pc = app.pixelColor
local function convert(path)
  local spr = Sprite{ fromFile = path }
  local odd = {}
  local function remap(c)
    local r, g, b, a = pc.rgbaR(c), pc.rgbaG(c), pc.rgbaB(c), pc.rgbaA(c)
    local nr, ng, nb, rounded = M.map(r, g, b)
    if rounded then odd[string.format("#%02x%02x%02x", r, g, b)] = true end
    return pc.rgba(nr, ng, nb, a)
  end
  if spr.colorMode == ColorMode.INDEXED then
    for _, pal in ipairs(spr.palettes) do
      for i = 0, #pal - 1 do
        local c = pal:getColor(i)
        local v = remap(pc.rgba(c.red, c.green, c.blue, c.alpha))
        pal:setColor(i, Color(v))
      end
    end
  elseif spr.colorMode == ColorMode.RGB then
    for _, cel in ipairs(spr.cels) do
      local img = cel.image:clone()
      local cache = {}
      for it in img:pixels() do
        local v = it()
        if pc.rgbaA(v) > 0 then
          local m = cache[v]
          if not m then m = remap(v); cache[v] = m end
          if m ~= v then it(m) end
        end
      end
      cel.image = img
    end
    local pal = Palette(64)
    local i = 0
    for _, r in ipairs(LEVELS) do for _, g in ipairs(LEVELS) do for _, b in ipairs(LEVELS) do
      pal:setColor(i, Color{ r = r, g = g, b = b, a = 255 }); i = i + 1
    end end end
    spr:setPalette(pal)
  end
  spr:saveAs(path)
  spr:close()
  local list = {}
  for k in pairs(odd) do list[#list + 1] = k end
  table.sort(list)
  print(path .. (#list > 0 and ("\trounded: " .. table.concat(list, " ")) or ""))
end
if P.f then convert(P.f) end
if P.dir then
  local function walk(d)
    for _, name in ipairs(app.fs.listFiles(d)) do
      local full = app.fs.joinPath(d, name)
      if app.fs.isDirectory(full) then walk(full)
      elseif name:match("%.aseprite$") then convert(full) end
    end
  end
  walk(P.dir)
end
