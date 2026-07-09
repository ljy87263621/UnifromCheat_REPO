from __future__ import annotations

from dataclasses import dataclass
import struct
from pathlib import Path

from ..common.features import FEATURE_SPECS, RESOURCE_STATE_OFFSETS, RESOURCE_VALUE_PATHS, RESOLVABLE_FEATURE_NAMES, FeatureSpec
from ..common.pe_image import PEImage
from ..common.signature import Pattern, choose_nearest_match
from ..common.winmem import ModuleInfo, WinProcess, find_module, find_process_id
from ..common.x64 import build_capture_stub, build_force_bool_stub, build_force_xmm0_float_stub, build_instant_research_stub, patch_jump


@dataclass(frozen=True)
class ResolvedFeature:
    name: str
    rva: int
    match_count: int
    anchor_rvas: tuple[int, ...]
    ambiguous: bool
    selection_method: str


@dataclass
class ActiveHook:
    feature: FeatureSpec
    resolved: ResolvedFeature
    target_address: int
    cave_address: int
    original: bytes
    slot_addresses: dict[str, int]


class OfflineResolver:
    def __init__(self, dll_path: str | Path):
        self.image = PEImage(dll_path)
        self.text_rva, self.text_data = self.image.section_bytes(".text")

    def resolve(self, spec: FeatureSpec) -> ResolvedFeature:
        pattern = Pattern.parse(spec.signature)
        start_offsets = pattern.find_all(self.text_data)
        start_rvas = [self.text_rva + offset for offset in start_offsets]
        if not start_rvas:
            raise ValueError(f"{spec.name}: signature not found")
        if len(start_rvas) > 1 and not spec.allow_ambiguous:
            raise ValueError(f"{spec.name}: signature matched {len(start_rvas)} locations")

        anchor_rvas = tuple(start + spec.anchor_offset for start in start_rvas)
        if spec.candidate_index is not None and len(anchor_rvas) > spec.candidate_index:
            rva = anchor_rvas[spec.candidate_index]
            selection_method = f"candidate_index:{spec.candidate_index}"
        else:
            rva = choose_nearest_match(start_rvas, anchor_offset=spec.anchor_offset, rva_hint=spec.rva_hint)
            selection_method = "nearest_rva_hint"
        original = self.image.read_rva(rva, len(spec.original))
        if original != spec.original:
            found = " ".join(f"{byte:02X}" for byte in original)
            expected = " ".join(f"{byte:02X}" for byte in spec.original)
            raise ValueError(f"{spec.name}: original bytes mismatch, expected {expected}, found {found}")

        return ResolvedFeature(
            name=spec.name,
            rva=rva,
            match_count=len(start_rvas),
            anchor_rvas=anchor_rvas,
            ambiguous=len(start_rvas) > 1,
            selection_method=selection_method,
        )


def resolve_value_address(path_name: str, slots: dict[str, int]) -> int:
    path = RESOURCE_VALUE_PATHS[path_name]
    address = 0
    for slot in path.slots:
        value = int(slots.get(slot, 0))
        if value == 0:
            raise ValueError(f"slot {slot} has not been captured yet")
        address += value
    return address + path.dynamic_offset + path.constant_offset


class ExternalTrainerBackend:
    process_name = "Diplomacy is Not an Option.exe"
    module_name = "lib_burst_generated.dll"

    def __init__(self):
        self.pid: int | None = None
        self.module: ModuleInfo | None = None
        self.process: WinProcess | None = None
        self.resolved: dict[str, ResolvedFeature] = {}
        self.active_hooks: dict[str, ActiveHook] = {}
        self.resource_state_address: int | None = None

    def attach(self, pid: int | None = None) -> None:
        target_pid = pid or find_process_id(self.process_name)
        if target_pid is None:
            raise RuntimeError(f"{self.process_name} is not running")
        module = find_module(target_pid, self.module_name)
        if module is None:
            raise RuntimeError(f"{self.module_name} is not loaded in PID {target_pid}")
        self.detach()
        self.pid = target_pid
        self.module = module
        self.process = WinProcess(target_pid)
        self.resolve_all()

    def detach(self) -> None:
        for name in list(self.active_hooks):
            try:
                self.disable_hook(name)
            except Exception:
                pass
        if self.process is not None:
            self.process.close()
        self.process = None
        self.pid = None
        self.module = None
        self.resolved = {}
        self.resource_state_address = None

    def resolve_all(self, feature_names: tuple[str, ...] = RESOLVABLE_FEATURE_NAMES) -> dict[str, ResolvedFeature]:
        if self.module is None:
            raise RuntimeError("not attached")
        resolver = OfflineResolver(self.module.path)
        self.resolved = {name: resolver.resolve(FEATURE_SPECS[name]) for name in feature_names}
        return self.resolved

    def status(self) -> dict[str, object]:
        return {
            "pid": self.pid,
            "module": str(self.module.path) if self.module else None,
            "module_base": self.module.base if self.module else None,
            "resolved": self.resolved,
            "active": sorted(self.active_hooks),
        }

    def enable_hook(self, name: str) -> None:
        if self.process is None or self.module is None:
            raise RuntimeError("not attached")
        if name in self.active_hooks:
            return

        spec = FEATURE_SPECS[name]
        resolved = self.resolved.get(name)
        if resolved is None:
            resolved = OfflineResolver(self.module.path).resolve(spec)
            self.resolved[name] = resolved

        target = self.module.base + resolved.rva
        current = self.process.read(target, spec.overwrite_len)
        if current != spec.original:
            found = " ".join(f"{byte:02X}" for byte in current)
            raise RuntimeError(f"{name} target is not original bytes; current bytes are {found}")

        cave = self.process.alloc_near(target)
        try:
            if spec.kind == "instant_research":
                stub = build_instant_research_stub(cave_address=cave, return_address=target + spec.overwrite_len, original=spec.original)
            elif spec.kind in {"force_xmm0_float", "force_float_store"}:
                if spec.patch_float is None:
                    raise RuntimeError(f"{name} has no patch_float")
                stub = build_force_xmm0_float_stub(
                    cave_address=cave,
                    return_address=target + spec.overwrite_len,
                    original=spec.original,
                    value=spec.patch_float,
                )
            elif spec.kind == "force_bool":
                if spec.patch_bool is None:
                    raise RuntimeError(f"{name} has no patch_bool")
                stub = build_force_bool_stub(
                    cave_address=cave,
                    return_address=target + spec.overwrite_len,
                    original=spec.original,
                    value=spec.patch_bool,
                )
            else:
                stub = build_capture_stub(
                    cave_address=cave,
                    return_address=target + spec.overwrite_len,
                    original=spec.original,
                    capture_registers=spec.capture_registers,
                )
            self.process.write(cave, stub.code)
            patch = patch_jump(target, cave, spec.overwrite_len)
            self.process.suspend()
            try:
                old = self.process.protect(target, spec.overwrite_len, 0x40)
                self.process.write(target, patch)
                self.process.protect(target, spec.overwrite_len, old)
            finally:
                self.process.resume()
            self.active_hooks[name] = ActiveHook(spec, resolved, target, cave, spec.original, stub.slot_addresses)
        except Exception:
            self.process.free(cave)
            raise

    def disable_hook(self, name: str) -> None:
        if self.process is None:
            raise RuntimeError("not attached")
        hook = self.active_hooks.pop(name, None)
        if hook is None:
            return
        self.process.suspend()
        try:
            old = self.process.protect(hook.target_address, len(hook.original), 0x40)
            self.process.write(hook.target_address, hook.original)
            self.process.protect(hook.target_address, len(hook.original), old)
        finally:
            self.process.resume()
        self.process.free(hook.cave_address)

    def read_hook_slots(self, feature_name: str) -> dict[str, int]:
        if self.process is None:
            raise RuntimeError("not attached")
        hook = self.active_hooks.get(feature_name)
        if hook is None:
            raise RuntimeError(f"{feature_name} is not active")
        values: dict[str, int] = {}
        for register, address in hook.slot_addresses.items():
            values[register] = struct.unpack("<Q", self.process.read(address, 8))[0]
        return values

    def write_int32(self, address: int, value: int) -> None:
        if self.process is None:
            raise RuntimeError("not attached")
        self.process.write(address, struct.pack("<i", int(value)))

    def write_float(self, address: int, value: float) -> None:
        if self.process is None:
            raise RuntimeError("not attached")
        self.process.write(address, struct.pack("<f", float(value)))

    def read_int32(self, address: int) -> int:
        if self.process is None:
            raise RuntimeError("not attached")
        return struct.unpack("<i", self.process.read(address, 4))[0]

    def read_float(self, address: int) -> float:
        if self.process is None:
            raise RuntimeError("not attached")
        return struct.unpack("<f", self.process.read(address, 4))[0]

    def read_resource(self, path_name: str) -> tuple[int, int]:
        if path_name in {"crystal", "coin"}:
            return self.read_resource_state(path_name)
        path = RESOURCE_VALUE_PATHS[path_name]
        slots = self.read_hook_slots(path.feature_name)
        address = resolve_value_address(path_name, slots)
        return address, self.read_int32(address)

    def write_resource(self, path_name: str, value: int) -> int:
        if path_name in {"crystal", "coin"}:
            address, _ = self.read_resource_state(path_name)
            self.write_int32(address, value)
            return address
        path = RESOURCE_VALUE_PATHS[path_name]
        slots = self.read_hook_slots(path.feature_name)
        address = resolve_value_address(path_name, slots)
        self.write_int32(address, value)
        return address

    def read_resource_state(self, path_name: str) -> tuple[int, int]:
        if self.process is None:
            raise RuntimeError("not attached")
        if path_name not in RESOURCE_STATE_OFFSETS:
            raise RuntimeError(f"{path_name} is not in GameState.ResourceState")
        base = self.locate_resource_state()
        address = base + RESOURCE_STATE_OFFSETS[path_name]
        return address, self.read_int32(address)

    def locate_resource_state(self) -> int:
        if self.process is None:
            raise RuntimeError("not attached")
        if self.resource_state_address is not None and self._resource_state_matches(self.resource_state_address):
            return self.resource_state_address

        return self._locate_resource_state_by_hooked_values()

    def _locate_resource_state_by_hooked_values(self) -> int:
        if self.process is None:
            raise RuntimeError("not attached")
        known = self._read_available_hooked_resource_values()
        scans = self._resource_state_scan_patterns(known)
        if not scans:
            ready = ", ".join(sorted(known)) or "none"
            raise RuntimeError(f"resource captures are not ready for ResourceState scan; captured: {ready}")

        for region in self.process.readable_private_regions():
            if region.size > 0x2000000:
                continue
            try:
                data = self.process.read(region.base, region.size)
            except (MemoryError, OSError):
                continue
            for pattern, base_delta in scans:
                start = 0
                while True:
                    index = data.find(pattern, start)
                    if index < 0:
                        break
                    candidate = region.base + index + base_delta
                    if (
                        candidate % 4 == 0
                        and candidate >= region.base
                        and candidate + 28 <= region.base + region.size
                        and self._resource_state_matches(
                            candidate,
                            food=known.get("food"),
                            wood=known.get("wood"),
                            stone=known.get("stone"),
                            iron=known.get("iron"),
                        )
                    ):
                        self.resource_state_address = candidate
                        return candidate
                    start = index + 4
        raise RuntimeError("GameState.ResourceState was not found")

    def _read_available_hooked_resource_values(self) -> dict[str, int]:
        values: dict[str, int] = {}
        for name in ("food", "wood", "stone", "iron"):
            try:
                values[name] = self._read_hooked_resource_value(name)
            except (KeyError, RuntimeError, ValueError, OSError):
                continue
        return values

    @staticmethod
    def _resource_state_scan_patterns(known: dict[str, int]) -> tuple[tuple[bytes, int], ...]:
        scans: list[tuple[bytes, int]] = []
        if {"wood", "stone", "iron"} <= known.keys():
            scans.append((struct.pack("<iii", known["wood"], known["stone"], known["iron"]), -0x08))
        if {"wood", "stone"} <= known.keys():
            scans.append((struct.pack("<ii", known["wood"], known["stone"]), -0x08))
        if {"stone", "iron"} <= known.keys():
            scans.append((struct.pack("<ii", known["stone"], known["iron"]), -0x0C))
        return tuple(scans)

    def _read_hooked_resource_value(self, path_name: str) -> int:
        path = RESOURCE_VALUE_PATHS[path_name]
        slots = self.read_hook_slots(path.feature_name)
        address = resolve_value_address(path_name, slots)
        return self.read_int32(address)

    def _resource_state_matches(
        self,
        address: int,
        food: int | None = None,
        wood: int | None = None,
        stone: int | None = None,
        iron: int | None = None,
    ) -> bool:
        if self.process is None:
            return False
        try:
            values = struct.unpack("<7i", self.process.read(address, 28))
        except (OSError, struct.error):
            return False
        if any(value < 0 or value > 2_000_000_000 for value in values):
            return False
        if food is not None and values[0] != food:
            return False
        if wood is not None and values[2] != wood:
            return False
        if stone is not None and values[3] != stone:
            return False
        if iron is not None and values[4] != iron:
            return False
        money = values[5]
        souls = values[6]
        return 0 <= money <= 2_000_000_000 and 0 <= souls <= 2_000_000_000
