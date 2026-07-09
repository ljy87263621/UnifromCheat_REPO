from __future__ import annotations

import struct
from dataclasses import dataclass


REGISTER_CODES = {
    "rax": 0,
    "rcx": 1,
    "rdx": 2,
    "rbx": 3,
    "rsp": 4,
    "rbp": 5,
    "rsi": 6,
    "rdi": 7,
    "r8": 8,
    "r9": 9,
    "r10": 10,
    "r11": 11,
    "r12": 12,
    "r13": 13,
    "r14": 14,
    "r15": 15,
}


@dataclass(frozen=True)
class Stub:
    code: bytes
    slot_offsets: dict[str, int]
    slot_addresses: dict[str, int]


def encode_rel32_jmp(source_address: int, target_address: int) -> bytes:
    displacement = target_address - (source_address + 5)
    if not -(2**31) <= displacement < 2**31:
        raise ValueError("target is outside rel32 jump range")
    return b"\xE9" + struct.pack("<i", displacement)


def patch_jump(source_address: int, target_address: int, overwrite_len: int) -> bytes:
    if overwrite_len < 5:
        raise ValueError("overwrite length must be at least 5 bytes")
    return encode_rel32_jmp(source_address, target_address) + (b"\x90" * (overwrite_len - 5))


def _align(value: int, alignment: int) -> int:
    return (value + alignment - 1) & ~(alignment - 1)


def _encode_mov_rip_qword_from_reg(instruction_address: int, target_address: int, register: str) -> bytes:
    if register not in REGISTER_CODES:
        raise ValueError(f"unsupported register: {register}")
    code = REGISTER_CODES[register]
    rex = 0x48
    if code >= 8:
        rex |= 0x04
    modrm = 0x05 | ((code & 0x07) << 3)
    next_ip = instruction_address + 7
    displacement = target_address - next_ip
    if not -(2**31) <= displacement < 2**31:
        raise ValueError("RIP-relative store target is outside rel32 range")
    return bytes([rex, 0x89, modrm]) + struct.pack("<i", displacement)


def build_capture_stub(
    *,
    cave_address: int,
    return_address: int,
    original: bytes,
    capture_registers: tuple[str, ...],
) -> Stub:
    code = bytearray(original)
    move_count = len(capture_registers)
    jump_offset = len(original) + move_count * 7
    data_start = _align(jump_offset + 5, 8)

    slot_offsets = {register: index * 8 for index, register in enumerate(capture_registers)}
    slot_addresses = {register: cave_address + data_start + offset for register, offset in slot_offsets.items()}

    current_address = cave_address + len(code)
    for register in capture_registers:
        encoded = _encode_mov_rip_qword_from_reg(current_address, slot_addresses[register], register)
        code.extend(encoded)
        current_address += len(encoded)

    code.extend(encode_rel32_jmp(cave_address + len(code), return_address))
    while len(code) < data_start:
        code.append(0x90)
    code.extend(b"\x00" * (len(capture_registers) * 8))
    return Stub(bytes(code), slot_offsets, slot_addresses)


def build_instant_research_stub(*, cave_address: int, return_address: int, original: bytes) -> Stub:
    body = bytearray()
    body.extend(b"\x50")
    body.extend(b"\xB8\x00\x00\x80\x3F")
    body.extend(b"\x66\x0F\x6E\xC0")
    body.extend(b"\x58")
    body.extend(original)
    body.extend(encode_rel32_jmp(cave_address + len(body), return_address))
    return Stub(bytes(body), {}, {})


def build_force_xmm0_float_stub(*, cave_address: int, return_address: int, original: bytes, value: float) -> Stub:
    body = bytearray()
    body.extend(b"\x50")
    body.extend(b"\xB8" + struct.pack("<f", float(value)))
    body.extend(b"\x66\x0F\x6E\xC0")
    body.extend(b"\x58")
    body.extend(original)
    body.extend(encode_rel32_jmp(cave_address + len(body), return_address))
    return Stub(bytes(body), {}, {})


def build_force_bool_stub(*, cave_address: int, return_address: int, original: bytes, value: bool) -> Stub:
    body = bytearray()
    body.extend(b"\xB0\x01" if value else b"\x30\xC0")
    body.extend(original)
    body.extend(encode_rel32_jmp(cave_address + len(body), return_address))
    return Stub(bytes(body), {}, {})
