local out_path = [[C:\Users\ljy87\AppData\Local\Temp\ce_mono_api.txt]]
local out = assert(io.open(out_path, "w"))

local names = {}
for k, v in pairs(_G) do
  if type(k) == "string" and string.find(string.lower(k), "mono") then
    names[#names + 1] = k .. "=" .. type(v)
  end
end
table.sort(names)
for _, name in ipairs(names) do
  out:write(name, "\n")
end
out:close()
