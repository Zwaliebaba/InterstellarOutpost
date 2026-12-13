-- MiningRig, for RenderModels.lua. Station models are in world coordinates from the footprint's top corner
-- (X down-right, Y down-left, Z up), in world units, 16 to a tile.
-- After the sample screen: an asteroid being mined, with a molten dig site, and two rig modules on struts above it with
-- amber windows, a drill arm into the dig site and a beacon. The asteroid is painted by Rock.lua as the backdrop and the
-- rig is the model. It floats, with no deck. Four frames loop: the dig site's glow breathes. It cools when the rig is
-- dark, from the fourth damaged stage, and in the wreck.
local helpers = ...
local rock = dofile(helpers.here .. "Rock.lua")
local GLOW = {0.30, 0.35, 0.40, 0.35}
local model = {
  mode = "station", a = 2, b = 2, up = 36, pad = 8, down = 7, frames = #GLOW, duration = 0.15, seams = true,
  -- Where damage strikes, in order (Design/StationStates.md): the large module's front, its left face, the small module,
  -- the large module's top and the drill arm.
  breaches = {{32, 6, 20}, {26, 10, 20}, {4, 17, 28}, {26, 5, 25}, {16, 9, 10}},
  backdrop = function(img, _, ctx, frame)
    local glow = GLOW[frame]
    if ctx.state == "Dark" or ctx.state == "Destroyed" or (ctx.state == "Damaged" and ctx.stage >= 4) then glow = nil end
    rock.asteroid(img, 34, 46, 24, 7311, {craters = 4, squash = 0.86, hot = glow and {0.42, -0.12, glow} or nil})
  end,
  parts = function()
    local t = {}
    local function add(p) t[#t + 1] = p end
    -- The struts down to the rock, and the drill arm into the dig site.
    add({"rod", 24, 8, 16, 18, 8, 0, 0.6, "dark"})
    add({"rod", 30, 6, 16, 24, 10, 0, 0.6, "dark"})
    add({"rod", 22, 10, 18, 12, 8, 6, 0.6, "station"})
    add({"rod", 12, 8, 6, 12, 10, 4, 0.45, "hull"})
    -- The large module, with a band of windows.
    add({"box", 20, 32, 0, 10, 16, 25, "station", windows = {4, 2.5, 0.62, 0.99, z0 = 20, z1 = 22.5}})
    -- The small module on its leg, with one long window.
    add({"rod", 3.5, 13.5, 16, 3.5, 13.5, 25, 0.5, "dark"})
    add({"box", 0, 7, 10, 17, 25, 31, "station"})
    add({"box", 1, 6, 16.9, 17.3, 27.5, 29.5, "amber"})
    -- The beacon on the large module.
    add({"rod", 21, 1, 25, 21, 1, 31, 0.35, "dark"}); add({"sphere", 21, 1, 31.6, 0.8, "redlamp"})
    return t
  end,
}
return model
