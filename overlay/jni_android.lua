-- PS Vita stub for the game's Android JNI bridge. There is no Java VM on the
-- Vita: every call answers "nothing", which the game treats as a feature
-- being unavailable.
local stub = {}
local function noop() return nil end
function stub.get_system_property(name) return "" end
return setmetatable(stub, {
  __index = function(t, k)
    print("[vita] jni_android." .. tostring(k) .. " stubbed")
    rawset(t, k, noop)
    return noop
  end,
})
