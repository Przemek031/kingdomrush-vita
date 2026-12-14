-- PS Vita override: load the game's own feature list, then switch off every
-- platform service (Google Play, Firebase, ads, purchases...). None of them
-- exist on the Vita and they all go through Android JNI.
-- The original file is shadowed by this one (app0:/overlay), so read it
-- straight from the game folder.
local chunk = loadfile(love.filesystem.getSource() .. "/features.lua")
if not chunk then chunk = assert(love.filesystem.load("features_orig.lua")) end
local ret = chunk()
local t = ret
if type(t) ~= "table" then t = rawget(_G, "features") end
if type(t) == "table" and type(t.platform_services) == "table" then
  for name, svc in pairs(t.platform_services) do
    if type(svc) == "table" then
      svc.enabled = false
      svc.essential = false
    end
  end
  print("[vita] platform services disabled")
else
  print("[vita] features: unexpected shape " .. type(ret))
end
-- PS Vita: keep atlases as (compressed) images instead of copying every one
-- into an uncompressed Canvas; the copies do not fit in Vita graphics memory.
do
  local orig_require = require
  local hooked = false
  function require(name, ...)
    local m = orig_require(name, ...)
    if not hooked and name == "klove.image_db" and type(m) == "table" then
      hooked = true
      rawset(m, "use_canvas", nil)
      local mt = getmetatable(m) or {}
      local prev = mt.__newindex
      mt.__newindex = function(t, k, v)
        if k == "use_canvas" then
          print("[vita] image_db.use_canvas forced off (wanted " .. tostring(v) .. ")")
          return
        end
        if prev then return prev(t, k, v) end
        rawset(t, k, v)
      end
      setmetatable(m, mt)
    end
    return m
  end
end

return ret
