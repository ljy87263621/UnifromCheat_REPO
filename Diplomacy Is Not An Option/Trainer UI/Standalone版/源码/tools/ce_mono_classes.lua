local out_path = [[C:\Users\ljy87\AppData\Local\Temp\ce_mono_classes.txt]]
local out = assert(io.open(out_path, "w"))

local function line(text)
  out:write(tostring(text), "\n")
end

LaunchMonoDataCollector()
local domains = mono_enumDomains()
if domains and domains[1] then mono_setCurrentDomain(domains[1]) end

local images = mono_enumImages()
line("images=" .. tostring(images and #images or "nil"))
for _, image in ipairs(images or {}) do
  local image_ptr = image.image or image
  local image_name = image.name or mono_image_get_name(image_ptr)
  if image_name and string.find(image_name, "DNO.Main") then
    line("image=" .. image_name .. " ptr=" .. tostring(image_ptr))
    local classes = mono_image_enumClasses(image_ptr)
    line("classes=" .. tostring(classes and #classes or "nil"))
    for _, klass in ipairs(classes or {}) do
      local namespace = klass.namespace or ""
      local name = klass.classname or klass.name or ""
      local full = namespace .. "." .. name
      if string.find(full, "Construction") or string.find(full, "ArmyTraining") or string.find(full, "MoveSystem") or string.find(full, "ResearchSystem") then
        line("class " .. full .. " ptr=" .. tostring(klass.class))
      end
    end
  end
end

out:close()
