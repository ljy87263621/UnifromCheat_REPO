local temp_dir = os.getenv("TEMP") or os.getenv("TMP") or "."
local out_path = temp_dir .. "\\dino_mono_sdk_dump.json"
local status_path = temp_dir .. "\\dino_mono_sdk_dump.status.txt"

local function write_status(text)
  local status = assert(io.open(status_path, "w"))
  status:write(text)
  status:close()
end

local function json_escape(value)
  value = tostring(value)
  value = value:gsub("\\", "\\\\")
  value = value:gsub("\"", "\\\"")
  value = value:gsub("\b", "\\b")
  value = value:gsub("\f", "\\f")
  value = value:gsub("\n", "\\n")
  value = value:gsub("\r", "\\r")
  value = value:gsub("\t", "\\t")
  return value
end

local function is_array(value)
  local max_index = 0
  local count = 0
  for key, _ in pairs(value) do
    if type(key) ~= "number" then
      return false
    end
    if key > max_index then
      max_index = key
    end
    count = count + 1
  end
  return max_index == count
end

local function json_encode(value)
  local value_type = type(value)
  if value_type == "nil" then
    return "null"
  end
  if value_type == "boolean" then
    return value and "true" or "false"
  end
  if value_type == "number" then
    return tostring(value)
  end
  if value_type == "string" then
    return "\"" .. json_escape(value) .. "\""
  end
  if value_type ~= "table" then
    return "\"" .. json_escape(value) .. "\""
  end

  local parts = {}
  if is_array(value) then
    for index = 1, #value do
      parts[#parts + 1] = json_encode(value[index])
    end
    return "[" .. table.concat(parts, ",") .. "]"
  end

  local keys = {}
  for key, _ in pairs(value) do
    keys[#keys + 1] = key
  end
  table.sort(keys, function(left, right) return tostring(left) < tostring(right) end)
  for _, key in ipairs(keys) do
    parts[#parts + 1] = "\"" .. json_escape(key) .. "\":" .. json_encode(value[key])
  end
  return "{" .. table.concat(parts, ",") .. "}"
end

local function try_call(name, ...)
  local fn = _G[name]
  if type(fn) ~= "function" then
    return nil
  end
  local ok, result = pcall(fn, ...)
  if ok then
    return result
  end
  return nil
end

local function ptr_text(value)
  if value == nil then
    return nil
  end
  if type(value) == "number" then
    return string.format("0x%X", value)
  end
  return tostring(value)
end

local function field_name(field)
  local name = field.name or field.fieldname
  if not name and field.field then
    name = try_call("mono_field_getName", field.field)
  end
  return name or tostring(field.field or "")
end

local function field_offset(field)
  local offset = field.offset
  if offset == nil and field.field then
    offset = try_call("mono_field_getOffset", field.field)
  end
  return offset
end

local function method_name(method)
  local name = method.name
  if not name and method.method then
    name = try_call("mono_method_getName", method.method)
  end
  return name or tostring(method.method or "")
end

local function collect_class(class_info)
  local class_ptr = class_info.class or class_info.klass or class_info
  local namespace = class_info.namespace or ""
  local name = class_info.classname or class_info.name or try_call("mono_class_getName", class_ptr) or ""
  local result = {
    namespace = namespace,
    name = name,
    fullName = namespace ~= "" and (namespace .. "." .. name) or name,
    classPointer = ptr_text(class_ptr),
    fields = {},
    methods = {},
  }

  local fields = try_call("mono_class_enumFields", class_ptr)
  for _, field in ipairs(fields or {}) do
    result.fields[#result.fields + 1] = {
      name = field_name(field),
      offset = field_offset(field),
      type = tostring(field.typename or field.type or field.monotype or ""),
      pointer = ptr_text(field.field),
      isStatic = field.isStatic or field.static or false,
    }
  end

  local methods = try_call("mono_class_enumMethods", class_ptr)
  for _, method in ipairs(methods or {}) do
    local method_ptr = method.method or method
    result.methods[#result.methods + 1] = {
      name = method_name(method),
      pointer = ptr_text(method_ptr),
      signature = tostring(try_call("mono_method_getSignature", method_ptr) or ""),
    }
  end

  return result
end

local ok, err = pcall(function()
  write_status("starting")
  openProcess("Diplomacy is Not an Option.exe")
  mono_initialize()
  LaunchMonoDataCollector()

  local domains = mono_enumDomains()
  if domains and domains[1] then
    mono_setCurrentDomain(domains[1])
  end

  local dump = {
    process = "Diplomacy is Not an Option.exe",
    collector = "Cheat Engine MonoDataCollector",
    generatedAt = os.date("!%Y-%m-%dT%H:%M:%SZ"),
    domains = {},
    images = {},
  }

  for _, domain in ipairs(domains or {}) do
    dump.domains[#dump.domains + 1] = ptr_text(domain)
  end

  mono_enumImages(function(image_ptr)
    local image_name = try_call("mono_image_get_name", image_ptr) or ""
    local include = string.find(image_name, "DNO.Main") or string.find(image_name, "Assembly%-CSharp")
    if include then
      local image_dump = {
        name = image_name,
        imagePointer = ptr_text(image_ptr),
        classes = {},
      }
      local classes = try_call("mono_image_enumClasses", image_ptr)
      for _, class_info in ipairs(classes or {}) do
        image_dump.classes[#image_dump.classes + 1] = collect_class(class_info)
      end
      dump.images[#dump.images + 1] = image_dump
    end
  end)

  local out = assert(io.open(out_path, "w"))
  out:write(json_encode(dump))
  out:close()
  write_status("ok:" .. out_path)
end)

if not ok then
  write_status("error:" .. tostring(err))
end
