from dino_trainer.x64 import build_capture_stub, build_force_xmm0_float_stub, build_instant_research_stub, encode_rel32_jmp


def test_rel32_jump_encoding_uses_next_instruction():
    assert encode_rel32_jmp(0x1000, 0x1010) == bytes.fromhex("E9 0B 00 00 00")


def test_capture_stub_stores_extended_registers_with_rip_relative_moves():
    stub = build_capture_stub(
        cave_address=0x20000000,
        return_address=0x10000005,
        original=bytes.fromhex("45 2B 54 13 44"),
        capture_registers=("r11", "rdx"),
    )

    assert stub.code.startswith(bytes.fromhex("45 2B 54 13 44"))
    assert bytes.fromhex("4C 89 1D") in stub.code
    assert bytes.fromhex("48 89 15") in stub.code
    assert stub.slot_offsets == {"r11": 0, "rdx": 8}


def test_instant_research_stub_preserves_rax_around_movd():
    stub = build_instant_research_stub(
        cave_address=0x30000000,
        return_address=0x10000005,
        original=bytes.fromhex("F3 41 0F 11 06"),
    )

    assert stub.code.startswith(bytes.fromhex("50 B8 00 00 80 3F 66 0F 6E C0 58"))
    assert stub.slot_offsets == {}


def test_force_xmm0_float_stub_loads_requested_float_before_original_store():
    stub = build_force_xmm0_float_stub(
        cave_address=0x30000000,
        return_address=0x10000005,
        original=bytes.fromhex("F3 41 0F 11 06"),
        value=2.5,
    )

    assert stub.code.startswith(bytes.fromhex("50 B8 00 00 20 40 66 0F 6E C0 58 F3 41 0F 11 06"))
    assert stub.slot_offsets == {}
