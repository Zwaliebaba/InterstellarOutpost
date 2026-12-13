-- The standard palette is VGA's default 256 colours, mode 13h (Design.md, "Palette"; ADR-027): the 16 EGA colours,
-- a 16-step grey ramp, 216 colours in nine ramps of 24 hues (three intensities by three saturations) and 8 blacks.
-- Each 6-bit DAC level v is v * 255 / 63, rounded. APOLLO_TO_VGA is how the Apollo art was converted, one Apollo
-- colour to one VGA colour: Apollo's greys onto VGA's neutral greys, and every colour ramp chosen as a whole so its
-- steps stay distinct and in order of lightness. Only the hull greys become the four hull steps the faction recolour
-- swaps (#454545 #929292 #b6b6b6 #cacaca).
-- As a script: params f (an .aseprite file) or dir (a folder, recursively), converted in place. Every cel of every
-- layer is remapped (an indexed sprite's palette entries instead); a colour that is neither Apollo nor VGA becomes
-- the nearest VGA colour and is reported. An RGB sprite's palette becomes the 256 VGA entries, in VGA's order.
local APOLLO_TO_VGA = {
  ["#090a14"] = "#000000",
  ["#10141f"] = "#141414",
  ["#151d28"] = "#202020",
  ["#202e37"] = "#2d2d2d",
  ["#394a50"] = "#454545",
  ["#577277"] = "#717171",
  ["#819796"] = "#929292",
  ["#a8b5b2"] = "#b6b6b6",
  ["#c7cfcc"] = "#cacaca",
  ["#ebede9"] = "#e3e3e3",
  ["#172038"] = "#002041",
  ["#253a5e"] = "#003971",
  ["#3c5e8b"] = "#005571",
  ["#4f8fba"] = "#007dff",
  ["#73bed3"] = "#00beff",
  ["#a4dddb"] = "#7ddfff",
  ["#19332d"] = "#204128",
  ["#25562e"] = "#00711c",
  ["#468232"] = "#00aa00",
  ["#75a743"] = "#55ff55",
  ["#a8ca58"] = "#beff00",
  ["#d0da91"] = "#dbffb6",
  ["#341c27"] = "#412028",
  ["#4d2b32"] = "#412d35",
  ["#7a4841"] = "#714539",
  ["#ad7757"] = "#aa5500",
  ["#c09473"] = "#ff9e7d",
  ["#d7b594"] = "#ffbe7d",
  ["#e7d5b3"] = "#ffdbb6",
  ["#602c2c"] = "#713939",
  ["#884b2b"] = "#715539",
  ["#be772b"] = "#ff7d00",
  ["#de9e41"] = "#ffbe00",
  ["#e8c170"] = "#ffdf7d",
  ["#241527"] = "#282041",
  ["#411d31"] = "#412031",
  ["#752438"] = "#71001c",
  ["#a53030"] = "#aa0000",
  ["#cf573c"] = "#ff0000",
  ["#da863e"] = "#ff7d00",
  ["#1e1d39"] = "#202041",
  ["#402751"] = "#412041",
  ["#7a367b"] = "#713971",
  ["#a23e8c"] = "#aa00aa",
  ["#c65197"] = "#ff00be",
  ["#df84a5"] = "#ff7dbe",
}
local M = {APOLLO_TO_VGA = APOLLO_TO_VGA}

-- The 256 entries as 6-bit DAC levels, in VGA's order.
local DAC = {
  {0, 0, 0}, {0, 0, 42}, {0, 42, 0}, {0, 42, 42}, {42, 0, 0}, {42, 0, 42}, {42, 21, 0}, {42, 42, 42},
  {21, 21, 21}, {21, 21, 63}, {21, 63, 21}, {21, 63, 63}, {63, 21, 21}, {63, 21, 63}, {63, 63, 21}, {63, 63, 63},
}
for _, v in ipairs({0, 5, 8, 11, 14, 17, 20, 24, 28, 32, 36, 40, 45, 50, 56, 63}) do DAC[#DAC + 1] = {v, v, v} end
-- Intensity high, medium, low; within each, saturation high, medium, low: the five levels of one hue ramp.
local RAMPS = {
  {0, 16, 31, 47, 63}, {31, 39, 47, 55, 63}, {45, 49, 54, 58, 63},
  {0, 7, 14, 21, 28}, {14, 17, 21, 24, 28}, {20, 22, 24, 26, 28},
  {0, 4, 8, 12, 16}, {8, 10, 12, 14, 16}, {11, 12, 13, 15, 16},
}
for _, l in ipairs(RAMPS) do
  local a, b, c, d, e = l[1], l[2], l[3], l[4], l[5]
  -- blue, to magenta, to red, to yellow, to green, to cyan, and back towards blue
  for _, t in ipairs({
    {a, a, e}, {b, a, e}, {c, a, e}, {d, a, e}, {e, a, e}, {e, a, d}, {e, a, c}, {e, a, b},
    {e, a, a}, {e, b, a}, {e, c, a}, {e, d, a}, {e, e, a}, {d, e, a}, {c, e, a}, {b, e, a},
    {a, e, a}, {a, e, b}, {a, e, c}, {a, e, d}, {a, e, e}, {a, d, e}, {a, c, e}, {a, b, e},
  }) do DAC[#DAC + 1] = t end
end
for _ = 1, 8 do DAC[#DAC + 1] = {0, 0, 0} end
assert(#DAC == 256)

local VGA, IS_VGA = {}, {}
for i, t in ipairs(DAC) do
  local r, g, b = math.floor(t[1] * 255 / 63 + 0.5), math.floor(t[2] * 255 / 63 + 0.5), math.floor(t[3] * 255 / 63 + 0.5)
  VGA[i] = {r, g, b}
  IS_VGA[r * 65536 + g * 256 + b] = true
end
M.VGA = VGA
function M.isVga(r, g, b) return IS_VGA[r * 65536 + g * 256 + b] == true end
local function nearest(r, g, b)
  local best, bd
  for _, c in ipairs(VGA) do
    local d = 3 * (r - c[1]) ^ 2 + 4 * (g - c[2]) ^ 2 + 2 * (b - c[3]) ^ 2
    if not bd or d < bd then best, bd = c, d end
  end
  return best[1], best[2], best[3]
end
-- The VGA colour for r, g, b: the table's for an Apollo colour, itself for a VGA one, else the nearest (and flagged).
function M.map(r, g, b)
  local to = APOLLO_TO_VGA[string.format("#%02x%02x%02x", r, g, b)]
  if to then return tonumber(to:sub(2, 3), 16), tonumber(to:sub(4, 5), 16), tonumber(to:sub(6, 7), 16), false end
  if M.isVga(r, g, b) then return r, g, b, false end
  local nr, ng, nb = nearest(r, g, b)
  return nr, ng, nb, true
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
    local pal = Palette(256)
    for i, c in ipairs(VGA) do pal:setColor(i - 1, Color{ r = c[1], g = c[2], b = c[3], a = 255 }) end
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
