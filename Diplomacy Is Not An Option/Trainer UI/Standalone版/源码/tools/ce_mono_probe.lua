local out_path = [[C:\Users\ljy87\AppData\Local\Temp\ce_mono_probe.txt]]
local out = assert(io.open(out_path, "w"))

local function line(text)
  out:write(tostring(text), "\n")
end

local function show(name, fn)
  local ok, result = pcall(fn)
  if ok then
    line(name .. ": " .. tostring(result))
  else
    line(name .. " ERROR: " .. tostring(result))
  end
end

LaunchMonoDataCollector()
local domains = mono_enumDomains()
if domains and domains[1] then
  mono_setCurrentDomain(domains[1])
end

local targets = {
  {"Systems.ConstructionSystems", "ConstructionSystem"},
  {"Systems", "ArmyTrainingSystem"},
  {"Systems", "MoveSystem"},
  {"Systems", "ResearchSystem"},
}

for _, target in ipairs(targets) do
  local namespace = target[1]
  local class_name = target[2]
  show("class " .. namespace .. "." .. class_name, function()
    local klass = mono_findClass(namespace, class_name)
    if not klass or klass == 0 then return "nil" end
    line("  classptr=" .. string.format("%X", klass))
    local methods = mono_class_enumMethods(klass)
    if methods then
      for i, method in ipairs(methods) do
        local name = method.name or mono_method_getName(method.method)
        if name and (name == "OnUpdateSimulation" or name == "Schedule" or name == "ScheduleParallel" or string.find(name, "Execute") or string.find(name, "Run")) then
          line("  method " .. tostring(name) .. " ptr=" .. tostring(method.method))
        end
      end
      line("  method_count=" .. tostring(#methods))
    end
    return "ok"
  end)
end

out:close()
