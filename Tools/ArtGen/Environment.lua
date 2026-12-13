-- Art/Environment: three asteroids and a planet. params: outdir.
local HERE = debug.getinfo(1, "S").source:match("^@(.*[/\\])") or ""
local iso = dofile(HERE .. "Iso.lua")
local rock = dofile(HERE .. "Rock.lua")
local out = app.params["outdir"]
local function make(name, w, h, layer, draw)
  local spr, layers = iso.sprite(w, h, {layer})
  local img = Image(w, h, ColorMode.RGB)
  draw(img)
  spr:newCel(layers[layer], 1, img, Point(0, 0))
  spr:saveAs(out .. "/" .. name .. ".aseprite")
  spr:close()
  print("saved", name)
end
make("Asteroid-Large", 64, 64, "Rock", function(img) rock.asteroid(img, 32, 33, 27, 4101, {craters = 6}) end)
make("Asteroid-Medium", 48, 48, "Rock", function(img) rock.asteroid(img, 24, 25, 19, 2203, {craters = 4}) end)
make("Asteroid-Small", 24, 24, "Rock", function(img) rock.asteroid(img, 12, 12, 9, 917, {craters = 2}) end)
make("Planet", 136, 136, "Planet", function(img) rock.planet(img, 68, 68, 63, 31) end)
