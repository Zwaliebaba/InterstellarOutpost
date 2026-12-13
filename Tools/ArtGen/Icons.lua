-- Two small sprites: the class glyphs that stand in for ships too small to read (one frame and tag per class,
-- drawn in the hull's grey steps so the faction recolour applies, with a dark outline), and Effect-MiningSpark,
-- the glow and sparks at a miner's cutter head (Gun_D<n>). params: icons, spark.
local HERE = debug.getinfo(1, "S").source:match("^@(.*[/\\])") or ""
local iso = dofile(HERE .. "Iso.lua")
local hex = iso.hex
local FILL, SHADE, OUTLINE = hex("#c7cfcc"), hex("#819796"), hex("#151d28")
local GLYPHS = {
  {"Fighter", {"..x..", ".xxx.", "xx.xx", "x...x"}},
  {"Probe", {"..x..", ".xox.", "xooox", ".xox.", "..x.."}},
  {"Frigate", {"...x...", "..xxx..", "..xxx..", ".xxoxx.", ".xxoxx.", "xxo.oxx", "x.....x"}},
  {"Miner", {"...xx..", "...x...", "..xxx..", ".xxxxx.", ".xoxox.", ".xxxxx.", ".xoxox.", ".xxxxx.", "..x.x.."}},
  {"Destroyer", {"...x...", "..xxx..", "..xxx..", ".xxxxx.", ".xxoxx.", "xxxoxxx", "xx.o.xx", "x.....x", ".xxxxx."}},
  {"ElectronicWarfare", {"....x....", "...xxx...", "..xx.xx..", ".xx.o.xx.", "xx.ooo.xx", ".xx.o.xx.", "..xx.xx..", "...xxx...", "....x...."}},
  {"Cruiser", {"...x...", "..xxx..", "..xxx..", ".xxxxx.", ".xxoxx.", "xxxoxxx", ".xxoxx.", ".xxxxx.", "..xxx..", "..xxx..", "...x..."}},
  {"Freighter", {".xxx.", "xxxxx", "xxxxx", ".....", "xxxxx", "xoxox", "xxxxx", ".....", "xxxxx", "xoxox", "xxxxx"}},
  {"Tanker", {"..xxx..", ".xxxxx.", "xxxoxxx", "xxoooxx", "xxoooxx", "xxoooxx", "xxxoxxx", ".xxxxx.", "..xxx.."}},
  {"Carrier", {"..xxx..", ".xxxxx.", "xxxxxxx", "xxoxxxx", "xxoxxxx", "xxoxxxx", "xxoxxxx", "xxoxxxx", "xxxxxxx", "xxxxxxx"}},
  {"Colonyship", {"...xxx...", ".xxxxxxx.", ".xoxoxox.", "xxxxxxxxx", "xxxxxxxxx", "xxxxxxxxx", ".xxxxxxx.", "..x...x.."}},
  {"Battleship", {".....x.....", "....xxx....", "....xxx....", "...xxxxx...", "..xxxoxxx..", ".xxxxoxxxx.", "xxxxxoxxxxx", "xxx.xox.xxx", "xx..xxx..xx", "x...xxx...x", "....xxx...."}},
}
local S = 15
local spr, layers = iso.sprite(S, S, {"Icon"})
for i, g in ipairs(GLYPHS) do
  if i > 1 then spr:newFrame() end
  local rows = g[2]
  local h, w = #rows, #rows[1]
  local ox, oy = (S - w) // 2, (S - h) // 2
  local img = Image(S, S, ColorMode.RGB)
  local solid = {}
  for y, row in ipairs(rows) do for x = 1, w do
    local ch = row:sub(x, x)
    if ch ~= "." then solid[(oy + y - 1) * S + ox + x - 1] = ch end
  end end
  for py = 0, S - 1 do for px = 0, S - 1 do
    local ch = solid[py * S + px]
    if ch then img:drawPixel(px, py, ch == "o" and SHADE or FILL)
    else
      for _, d in ipairs({{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) do
        local nx, ny = px + d[1], py + d[2]
        if nx >= 0 and nx < S and ny >= 0 and ny < S and solid[ny * S + nx] then img:drawPixel(px, py, OUTLINE) break end
      end
    end
  end end
  spr:newCel(layers["Icon"], i, img, Point(0, 0))
  local fill = Image(S, S, ColorMode.RGB); fill:clear(hex("#090a14"))
  spr:newCel(spr.layers[1], i, fill, Point(0, 0))
  local tag = spr:newTag(i, i); tag.name = g[1]
end
spr:saveAs(app.params["icons"])

-- The spark: a pulsing white-hot core, an orange glow round it, sparks thrown off and rock chips.
local W, N, C = 24, 8, 12
local spr2, l2 = iso.sprite(W, W, {"Effect"})
local RING = {hex("#ebede9"), hex("#e8c170"), hex("#de9e41"), hex("#cf573c"), hex("#a53030")}
local function hash(x, y, s)
  local n = (x * 374761393 + y * 668265263 + s * 2147483647) % 4294967296
  n = ((n ~ (n >> 13)) * 1274126177) % 4294967296
  return ((n ~ (n >> 16)) % 10000) / 10000
end
for f = 1, N do
  if f > 1 then spr2:newFrame() end
  local img = Image(W, W, ColorMode.RGB)
  local pulse = ({0, 0.6, 1, 0.6, 0.2, 0.8, 0.4, 0.1})[f]
  local R = 3.2 + pulse * 1.3
  for y = 0, W - 1 do for x = 0, W - 1 do
    local d = math.sqrt((x + 0.5 - C) ^ 2 + (y + 0.5 - C) ^ 2) + (hash(x, y, f) - 0.5) * 0.8
    if d < R then
      local k = math.min(#RING, 1 + math.floor(d / R * #RING))
      img:drawPixel(x, y, RING[k])
    end
  end end
  -- Sparks fly outward over four frames, then the next burst; two bursts staggered.
  for burst = 0, 1 do
    local t = (f - 1 + burst * 4) % N
    if t < 4 then
      for k = 1, 5 do
        local ang = hash(k, burst, 21) * 6.283
        local dist = R + 1 + t * (1.6 + hash(k, burst, 23))
        local x, y = math.floor(C + math.cos(ang) * dist), math.floor(C + math.sin(ang) * dist * 0.7)
        if x >= 0 and x < W and y >= 0 and y < W then img:drawPixel(x, y, RING[math.min(5, t + 2)]) end
      end
      -- A rock chip tumbling off.
      local ang = hash(burst, 1, 29) * 6.283
      local dist = R + 2 + t * 1.2
      local x, y = math.floor(C + math.cos(ang) * dist), math.floor(C + math.sin(ang) * dist * 0.7)
      if x >= 0 and x < W - 1 and y >= 0 and y < W then img:drawPixel(x, y, hex("#577277")); img:drawPixel(x + 1, y, hex("#394a50")) end
    end
  end
  spr2:newCel(l2["Effect"], f, img, Point(0, 0))
  local fill = Image(W, W, ColorMode.RGB); fill:clear(hex("#090a14"))
  spr2:newCel(spr2.layers[1], f, fill, Point(0, 0))
  spr2.frames[f].duration = 0.08
end
local tag = spr2:newTag(1, N); tag.name = "Mine_Loop"
spr2:saveAs(app.params["spark"])
print("saved")
