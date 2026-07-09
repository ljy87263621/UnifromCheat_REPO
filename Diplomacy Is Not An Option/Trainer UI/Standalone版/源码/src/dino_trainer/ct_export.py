from __future__ import annotations

from html import escape
import struct
from pathlib import Path

from .common.features import FEATURE_SPECS, RESOURCE_CAPTURE_HOOK_NAMES, RESOURCE_STATE_OFFSETS, RESOURCE_VALUE_PATHS, FeatureSpec


DEFAULT_CT_FEATURE_NAMES = ("research_instant",)


def _bytes_to_aob(data: bytes) -> str:
    return " ".join(f"{byte:02X}" for byte in data)


def _float_hex(value: float) -> str:
    return " ".join(f"{byte:02X}" for byte in struct.pack("<f", float(value)))


def _script_for_feature(spec: FeatureSpec) -> str:
    if spec.kind == "capture":
        raise ValueError(f"cannot export capture feature: {spec.name}")

    symbol = spec.name
    pattern = spec.signature
    original = _bytes_to_aob(spec.original)
    if spec.kind == "instant_research":
        body = "  push rax\n  mov eax,(float)1.0\n  movd xmm0,eax\n  pop rax"
    elif spec.kind in {"force_xmm0_float", "force_float_store"}:
        if spec.patch_float is None:
            raise ValueError(f"{spec.name} has no patch_float")
        body = f"  push rax\n  db B8 {_float_hex(spec.patch_float)}\n  movd xmm0,eax\n  pop rax"
    elif spec.kind == "force_bool":
        if spec.patch_bool is None:
            raise ValueError(f"{spec.name} has no patch_bool")
        body = "  mov al,1" if spec.patch_bool else "  xor al,al"
    else:
        raise ValueError(f"unsupported CT feature kind: {spec.kind}")

    nop_line = f"  nop {spec.overwrite_len - 5}\n" if spec.overwrite_len > 5 else ""
    return f"""[ENABLE]
aobscanmodule({symbol},lib_burst_generated.dll,{pattern})
alloc({symbol}_cave,1024,{symbol})
label({symbol}_return)
registersymbol({symbol})

{symbol}_cave:
{body}
  db {original}
  jmp {symbol}_return

{symbol}:
  jmp {symbol}_cave
{nop_line.rstrip()}
{symbol}_return:

[DISABLE]
{symbol}:
  db {original}

unregistersymbol({symbol})
dealloc({symbol}_cave)
"""


def _slot_symbol(feature_name: str, register: str) -> str:
    return f"dino_{feature_name}_{register}"


def _capture_script_for_feature(spec: FeatureSpec) -> str:
    if spec.kind != "capture":
        raise ValueError(f"not a capture feature: {spec.name}")

    symbol = spec.name
    original = _bytes_to_aob(spec.original)
    hook = f"{symbol}_hook"
    scan = f"{symbol}_scan"
    cave = f"{symbol}_cave"
    slot_symbols = [_slot_symbol(symbol, register) for register in spec.capture_registers]
    alloc_slots = "\n".join(f"alloc({slot},8)" for slot in slot_symbols)
    register_slots = "\n".join(f"registersymbol({slot})" for slot in slot_symbols)
    unregister_slots = "\n".join(f"unregistersymbol({slot})" for slot in slot_symbols)
    dealloc_slots = "\n".join(f"dealloc({slot})" for slot in slot_symbols)
    capture_lines = "\n".join(
        f"  mov [{_slot_symbol(symbol, register)}],{register}" for register in spec.capture_registers
    )
    slot_data = "\n".join(f"{slot}:\n  dq 0" for slot in slot_symbols)
    nop_line = f"  nop {spec.overwrite_len - 5}\n" if spec.overwrite_len > 5 else ""

    return f"""[ENABLE]
aobscanmodule({scan},lib_burst_generated.dll,{spec.signature})
define({hook},{scan}+{spec.anchor_offset:X})
assert({hook},{original})
alloc({cave},1024,{hook})
{alloc_slots}
label({symbol}_return)
registersymbol({hook})
{register_slots}

{cave}:
  db {original}
{capture_lines}
  jmp {symbol}_return

{slot_data}

{hook}:
  jmp {cave}
{nop_line.rstrip()}
{symbol}_return:

[DISABLE]
{hook}:
  db {original}

unregistersymbol({hook})
{unregister_slots}
dealloc({cave})
{dealloc_slots}
"""


def _resource_state_script() -> str:
    return """[ENABLE]
{$lua}
if syntaxcheck then return end

LaunchMonoDataCollector()
local domains = mono_enumDomains()
if not domains or not domains[1] then error("mono domain not found") end
local domain = domains[1]
mono_setCurrentDomain(domain)

local klass = mono_findClass("Systems.GameStateSystems", "GameState")
if not klass or klass == 0 then error("GameState class not found") end

local fields = mono_class_enumFields(klass)
local offset = nil
for _, field in ipairs(fields or {}) do
  local field_name = field.name or field.fieldname
  if (not field_name) and field.field and mono_field_getName then
    field_name = mono_field_getName(field.field)
  end
  if field_name == "ResourceState" then
    offset = field.offset
    if (not offset) and field.field and mono_field_getOffset then
      offset = mono_field_getOffset(field.field)
    end
    break
  end
end
if not offset then error("GameState.ResourceState field not found") end

local static_base = mono_class_getStaticFieldAddress(domain, klass)
if not static_base or static_base == 0 then error("GameState static field base not found") end

local address = static_base + offset
pcall(unregisterSymbol, "dino_resource_state")
registerSymbol("dino_resource_state", address, true)
{$asm}

[DISABLE]
{$lua}
if syntaxcheck then return end
pcall(unregisterSymbol, "dino_resource_state")
{$asm}
"""


def _entry(entry_id: int, description: str, variable_type: str, body: str, children: str = "") -> str:
    child_block = f"\n      <CheatEntries>\n{children}\n      </CheatEntries>" if children else ""
    return f"""    <CheatEntry>
      <ID>{entry_id}</ID>
      <Description>&quot;{escape(description)}&quot;</Description>
      <VariableType>{escape(variable_type)}</VariableType>
      <AssemblerScript>{escape(body)}</AssemblerScript>{child_block}
    </CheatEntry>"""


def _value_entry(entry_id: int, description: str, address: str, variable_type: str = "4 Bytes") -> str:
    return f"""        <CheatEntry>
          <ID>{entry_id}</ID>
          <Description>&quot;{escape(description)}&quot;</Description>
          <ShowAsSigned>0</ShowAsSigned>
          <VariableType>{escape(variable_type)}</VariableType>
          <Address>{escape(address)}</Address>
        </CheatEntry>"""


def _resource_address(resource_name: str) -> str:
    path = RESOURCE_VALUE_PATHS[resource_name]
    parts = [f"[{_slot_symbol(path.feature_name, slot)}]" for slot in path.slots]
    if path.dynamic_offset:
        parts.append(f"{path.dynamic_offset:X}")
    if path.constant_offset:
        parts.append(f"{path.constant_offset:X}")
    return "+".join(parts)


def _capture_entry(entry_id: int, value_id: int, feature_name: str, resource_name: str, description: str) -> str:
    child = _value_entry(value_id, description, _resource_address(resource_name))
    return _entry(entry_id, f"{description}数值初始化", "Auto Assembler Script", _capture_script_for_feature(FEATURE_SPECS[feature_name]), child)


def build_current_trainer_table() -> str:
    resource_entries = [
        _capture_entry(10, 11, "init", "food", "食物"),
        _capture_entry(20, 21, "wood", "wood", "木材"),
        _capture_entry(30, 31, "stone", "stone", "石材"),
        _capture_entry(40, 41, "iron", "iron", "铁"),
        _entry(
            50,
            "资源状态定位(GameState.ResourceState)",
            "Auto Assembler Script",
            _resource_state_script(),
            "\n".join(
                (
                    _value_entry(51, "水晶", f"dino_resource_state+{RESOURCE_STATE_OFFSETS['crystal']:X}"),
                    _value_entry(52, "金币", f"dino_resource_state+{RESOURCE_STATE_OFFSETS['coin']:X}"),
                )
            ),
        ),
    ]
    research_entry = _entry(
        100,
        "瞬间研究",
        "Auto Assembler Script",
        _script_for_feature(FEATURE_SPECS["research_instant"]),
    )
    joined = "\n".join(resource_entries + [research_entry])
    return f"""<?xml version="1.0" encoding="utf-8"?>
<CheatTable CheatEngineTableVersion="46">
  <CheatEntries>
    <CheatEntry>
      <ID>0</ID>
      <Description>&quot;Diplomacy 当前客户端逻辑&quot;</Description>
      <Options moHideChildren="1"/>
      <GroupHeader>1</GroupHeader>
      <CheatEntries>
{joined}
      </CheatEntries>
    </CheatEntry>
  </CheatEntries>
  <UserdefinedSymbols/>
</CheatTable>
"""


def build_cheat_table(specs: dict[str, FeatureSpec], feature_names: tuple[str, ...]) -> str:
    records = []
    for index, name in enumerate(feature_names, start=1):
        spec = specs[name]
        script = escape(_script_for_feature(spec))
        description = escape(spec.label)
        records.append(
            f"""    <CheatEntry>
      <ID>{index}</ID>
      <Description>&quot;{description}&quot;</Description>
      <VariableType>Auto Assembler Script</VariableType>
      <AssemblerScript>{script}</AssemblerScript>
    </CheatEntry>"""
        )

    joined = "\n".join(records)
    return f"""<?xml version="1.0" encoding="utf-8"?>
<CheatTable CheatEngineTableVersion="45">
  <CheatEntries>
    <CheatEntry>
      <ID>0</ID>
      <Description>&quot;Diplomacy Standalone Trainer&quot;</Description>
      <Options moHideChildren="1"/>
      <GroupHeader>1</GroupHeader>
      <CheatEntries>
{joined}
      </CheatEntries>
    </CheatEntry>
  </CheatEntries>
  <UserdefinedSymbols/>
</CheatTable>
"""


def write_cheat_table(path: str | Path, feature_names: tuple[str, ...] | None = None) -> Path:
    output_path = Path(path)
    output_path.parent.mkdir(parents=True, exist_ok=True)
    table = build_current_trainer_table() if feature_names is None else build_cheat_table(FEATURE_SPECS, feature_names)
    output_path.write_text(table, encoding="utf-8")
    return output_path
