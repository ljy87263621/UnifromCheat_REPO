local out_path = [[C:\Users\ljy87\AppData\Local\Temp\ce_diagnose_report.txt]]
local out = assert(io.open(out_path, "w"))

local function line(text)
  out:write(tostring(text), "\n")
end

local function show_call(name, fn)
  local ok, result = pcall(fn)
  if ok then
    line(name .. ": " .. tostring(result))
  else
    line(name .. " ERROR: " .. tostring(result))
  end
end

line("opened_process_id=" .. tostring(getOpenedProcessID()))
line("opened_process_name=" .. tostring(process))

show_call("lib_burst_base", function() return string.format("%X", getAddress("lib_burst_generated.dll")) end)
show_call("lib_burst_size", function()
  local modules = enumModules()
  for _, module in ipairs(modules) do
    if module.Name == "lib_burst_generated.dll" then
      return module.Size
    end
  end
  return "not found"
end)

local patterns = {
  research = "0F 10 00 F3 0F 59 06 F3 0F 5E C1 F3 41 0F 58 06 F3 41 0F 11 06",
  instant_build_old = "48 8B ?? ?? ?? ?? ?? 48 85 ?? 0F 84 ?? ?? ?? ?? F3 0F ?? ?? ?? ?? ?? ??",
  instant_train_old = "F3 0F ?? ?? ?? ?? ?? ?? F3 0F ?? ?? ?? ?? ?? ?? 0F 2F ??",
  free_build_train_old = "0F B6 ?? ?? ?? ?? ?? 84 C0 0F 84 ?? ?? ?? ?? 0F B6 ?? ?? ?? ?? ??",
  citizen_move_speed_old = "F3 0F 10 ?? ?? ?? ?? ?? F3 0F 59 ?? ?? ?? ?? ?? F3 0F 11 ?? ?? ?? ?? ??",
}

for name, pattern in pairs(patterns) do
  show_call("scan_" .. name, function()
    local result = AOBScanModule("lib_burst_generated.dll", pattern)
    if result == nil then
      return "nil"
    end
    local count = result.Count
    local first = count > 0 and result[0] or "-"
    result.destroy()
    return "count=" .. tostring(count) .. " first=" .. tostring(first)
  end)
end

show_call("mono_initialize", function()
  if mono_initialize == nil then return "missing" end
  return mono_initialize()
end)
show_call("LaunchMonoDataCollector", function()
  if LaunchMonoDataCollector == nil then return "missing" end
  return LaunchMonoDataCollector()
end)
show_call("mono_enumDomains", function()
  if mono_enumDomains == nil then return "missing" end
  local domains = mono_enumDomains()
  if domains == nil then return "nil" end
  return "count=" .. tostring(#domains)
end)

out:close()
