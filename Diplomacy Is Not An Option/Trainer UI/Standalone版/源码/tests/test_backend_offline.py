from pathlib import Path
import struct

from dino_trainer.backend import ExternalTrainerBackend, OfflineResolver, resolve_value_address
from dino_trainer.features import CONFIRMED_SIGNATURE_NAMES, FEATURE_SPECS, RESOLVABLE_FEATURE_NAMES


DLL_PATH = Path(
    r"D:\Apps\Steam\steamapps\common\Diplomacy is Not an Option"
    r"\Diplomacy is Not an Option_Data\Plugins\x86_64\lib_burst_generated.dll"
)


def test_offline_resolver_finds_all_current_features_from_disk_dll():
    resolver = OfflineResolver(DLL_PATH)

    resolved = {name: resolver.resolve(FEATURE_SPECS[name]).rva for name in CONFIRMED_SIGNATURE_NAMES}

    assert resolved["food"] == 0x26B149
    assert resolved["wood"] == 0x1BE8C6
    assert resolved["stone"] == 0x1BE9A3
    assert resolved["iron"] == 0x26B069
    assert resolved["crystal"] == 0x20CF0B
    assert resolved["coin"] == 0x22960B
    assert resolved["init"] == 0x26B149
    assert resolved["research_read"] == 0x6D9D1F


def test_default_resolver_surface_is_confirmed_signatures_only():
    assert RESOLVABLE_FEATURE_NAMES == (
        "wood",
        "stone",
        "iron",
        "init",
        "research_instant",
    )


def test_resolve_value_address_uses_slots_and_offsets():
    slots = {"r11": 0x100000, "r10": 0x300000, "rax": 0x500000, "rbx": 0x700, "rdx": 0x200}

    assert resolve_value_address("food", slots) == 0x100244
    assert resolve_value_address("wood", slots) == 0x500244
    assert resolve_value_address("stone", slots) == 0x500244
    assert resolve_value_address("iron", slots) == 0x300244
    assert resolve_value_address("crystal", slots) == 0x500744
    assert resolve_value_address("coin", slots) == 0x500744


def test_standalone_backend_has_no_cheat_engine_runtime_dependency():
    source = Path("src/dino_trainer/standalone/backend.py").read_text(encoding="utf-8")

    assert "Cheat Engine" not in source
    assert "MonoDataCollector" not in source
    assert "DINO_CE_EXE" not in source
    assert "subprocess" not in source


def test_resource_state_can_be_found_from_partial_resource_captures():
    class Region:
        base = 0x20000000
        size = 0x100

    class FakeProcess:
        def read(self, address: int, size: int) -> bytes:
            data = struct.pack("<7i", 579, 1900, 3773, 3583, 3107, 133, 71)
            if address == Region.base:
                return b"\x00" * 0x20 + data + b"\x00" * (size - 0x20 - len(data))
            if address == 0x200:
                return struct.pack("<Q", 0x1000)
            if address == 0x208:
                return struct.pack("<Q", 0x3000)
            if address == 0x210:
                return struct.pack("<Q", 0x3000)
            if address == 0x218:
                return struct.pack("<Q", 0x4000)
            offset = address - 0x20000020
            return data[offset : offset + size]

        def readable_private_regions(self, start: int = 0, stop: int = 0):
            return (Region(),)

    backend = ExternalTrainerBackend()
    backend.process = FakeProcess()
    backend._read_hooked_resource_value = lambda name: {"wood": 3773, "stone": 3583}[name]

    assert backend.read_resource("coin") == (0x20000034, 133)
    assert backend.read_resource("crystal") == (0x20000038, 71)
