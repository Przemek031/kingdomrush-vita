-- PS Vita stub for the game's Android JNI bridge. There is no Java VM on the
-- Vita: every call answers "nothing" (the game treats that as a feature
-- being unavailable), except the system locale, taken from the Vita language.
local stub = {}
local function noop() return nil end
function stub.get_system_property(name)
  if type(name) == "string" and name:lower():find("locale") then
    local locale = rawget(_G, "VITA_LOCALE") or "en_US"
    print("[vita] system locale " .. locale)
    return locale
  end
  return ""
end
return setmetatable(stub, {
  __index = function(t, k)
    print("[vita] jni_android." .. tostring(k) .. " stubbed")
    rawset(t, k, noop)
    return noop
  end,
})
