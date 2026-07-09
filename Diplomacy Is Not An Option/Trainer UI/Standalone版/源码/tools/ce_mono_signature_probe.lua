local out_path = [[C:\Users\ljy87\AppData\Local\Temp\ce_mono_signature_probe.txt]]
local out = assert(io.open(out_path, "w"))
local function line(text) out:write(tostring(text), "\n") end
local function show(name, fn)
  local ok, result = pcall(fn)
  if ok then line(name .. ": " .. tostring(result)) else line(name .. " ERROR: " .. tostring(result)) end
end

show("mono_initialize", function() return mono_initialize() end)
show("LaunchMonoDataCollector", function() return LaunchMonoDataCollector() end)
local domains = nil
show("mono_enumDomains", function()
  domains = mono_enumDomains()
  if type(domains) == "table" then
    for k, v in pairs(domains) do line("  domain[" .. tostring(k) .. "]=" .. tostring(v)) end
    return "table"
  end
  return domains
end)
local domain = domains and (domains[1] or domains[0])
show("mono_setCurrentDomain", function() return mono_setCurrentDomain(domain) end)

show("mono_enumAssemblies()", function() return mono_enumAssemblies() end)
show("mono_enumAssemblies(domain)", function() return mono_enumAssemblies(domain) end)
show("mono_enumImages()", function() return mono_enumImages() end)
show("mono_enumImages(domain)", function() return mono_enumImages(domain) end)
show("mono_findClass 2 args", function() return mono_findClass("Systems", "ResearchSystem") end)
show("mono_findClass 3 args nil", function() return mono_findClass(nil, "Systems", "ResearchSystem") end)
show("mono_findClass 3 args domain", function() return mono_findClass(domain, "Systems", "ResearchSystem") end)

out:close()
