#include "diplomacy/stub_builder.h"

#include <array>
#include <cstring>
#include <stdexcept>

namespace diplomacy {
namespace {

int RegisterCode(const std::string& name) {
    static const std::map<std::string, int> codes = {
        {"rax", 0}, {"rcx", 1}, {"rdx", 2}, {"rbx", 3},
        {"rsp", 4}, {"rbp", 5}, {"rsi", 6}, {"rdi", 7},
        {"r8", 8}, {"r9", 9}, {"r10", 10}, {"r11", 11},
        {"r12", 12}, {"r13", 13}, {"r14", 14}, {"r15", 15},
    };
    const auto found = codes.find(name);
    if (found == codes.end()) {
        throw std::invalid_argument("unsupported register: " + name);
    }
    return found->second;
}

std::uint32_t Align(std::uint32_t value, std::uint32_t alignment) {
    return (value + alignment - 1) & ~(alignment - 1);
}

void AppendInt32(std::vector<std::uint8_t>& out, std::int32_t value) {
    std::array<std::uint8_t, 4> bytes{};
    std::memcpy(bytes.data(), &value, sizeof(value));
    out.insert(out.end(), bytes.begin(), bytes.end());
}

void AppendFloat(std::vector<std::uint8_t>& out, float value) {
    std::array<std::uint8_t, 4> bytes{};
    std::memcpy(bytes.data(), &value, sizeof(value));
    out.insert(out.end(), bytes.begin(), bytes.end());
}

std::vector<std::uint8_t> EncodeMovRipQwordFromReg(
    std::uintptr_t instruction_address,
    std::uintptr_t target_address,
    const std::string& reg) {
    const int code = RegisterCode(reg);
    std::uint8_t rex = 0x48;
    if (code >= 8) {
        rex |= 0x04;
    }
    const std::uint8_t modrm = static_cast<std::uint8_t>(0x05 | ((code & 0x07) << 3));
    const auto next_ip = instruction_address + 7;
    const auto displacement = static_cast<std::int64_t>(target_address) - static_cast<std::int64_t>(next_ip);
    if (displacement < INT32_MIN || displacement > INT32_MAX) {
        throw std::out_of_range("RIP-relative store target is outside rel32 range");
    }

    std::vector<std::uint8_t> out{rex, 0x89, modrm};
    AppendInt32(out, static_cast<std::int32_t>(displacement));
    return out;
}

}  // namespace

std::vector<std::uint8_t> EncodeRel32Jump(std::uintptr_t source_address, std::uintptr_t target_address) {
    const auto displacement = static_cast<std::int64_t>(target_address) - static_cast<std::int64_t>(source_address + 5);
    if (displacement < INT32_MIN || displacement > INT32_MAX) {
        throw std::out_of_range("target is outside rel32 jump range");
    }
    std::vector<std::uint8_t> out{0xE9};
    AppendInt32(out, static_cast<std::int32_t>(displacement));
    return out;
}

std::vector<std::uint8_t> PatchJump(std::uintptr_t source_address, std::uintptr_t target_address, std::uint32_t overwrite_len) {
    if (overwrite_len < 5) {
        throw std::invalid_argument("overwrite length must be at least 5 bytes");
    }
    auto out = EncodeRel32Jump(source_address, target_address);
    out.insert(out.end(), overwrite_len - 5, 0x90);
    return out;
}

Stub BuildCaptureStub(
    std::uintptr_t cave_address,
    std::uintptr_t return_address,
    const std::vector<std::uint8_t>& original,
    const std::vector<std::string>& capture_registers) {
    Stub stub;
    stub.code = original;
    const auto jump_offset = static_cast<std::uint32_t>(original.size() + capture_registers.size() * 7);
    const auto data_start = Align(jump_offset + 5, 8);

    for (std::size_t index = 0; index < capture_registers.size(); ++index) {
        const auto slot_offset = static_cast<std::uint32_t>(index * 8);
        stub.slot_offsets[capture_registers[index]] = slot_offset;
        stub.slot_addresses[capture_registers[index]] = cave_address + data_start + slot_offset;
    }

    std::uintptr_t current_address = cave_address + stub.code.size();
    for (const auto& reg : capture_registers) {
        auto encoded = EncodeMovRipQwordFromReg(current_address, stub.slot_addresses[reg], reg);
        current_address += encoded.size();
        stub.code.insert(stub.code.end(), encoded.begin(), encoded.end());
    }

    auto jump = EncodeRel32Jump(cave_address + stub.code.size(), return_address);
    stub.code.insert(stub.code.end(), jump.begin(), jump.end());
    while (stub.code.size() < data_start) {
        stub.code.push_back(0x90);
    }
    stub.code.insert(stub.code.end(), capture_registers.size() * 8, 0x00);
    return stub;
}

Stub BuildInstantResearchStub(
    std::uintptr_t cave_address,
    std::uintptr_t return_address,
    const std::vector<std::uint8_t>& original) {
    Stub stub;
    stub.code = {0x50, 0xB8, 0x00, 0x00, 0x80, 0x3F, 0x66, 0x0F, 0x6E, 0xC0, 0x58};
    stub.code.insert(stub.code.end(), original.begin(), original.end());
    auto jump = EncodeRel32Jump(cave_address + stub.code.size(), return_address);
    stub.code.insert(stub.code.end(), jump.begin(), jump.end());
    return stub;
}

Stub BuildForceXmm0FloatStub(
    std::uintptr_t cave_address,
    std::uintptr_t return_address,
    const std::vector<std::uint8_t>& original,
    float value) {
    Stub stub;
    stub.code = {0x50, 0xB8};
    AppendFloat(stub.code, value);
    stub.code.insert(stub.code.end(), {0x66, 0x0F, 0x6E, 0xC0, 0x58});
    stub.code.insert(stub.code.end(), original.begin(), original.end());
    auto jump = EncodeRel32Jump(cave_address + stub.code.size(), return_address);
    stub.code.insert(stub.code.end(), jump.begin(), jump.end());
    return stub;
}

Stub BuildForceBoolStub(
    std::uintptr_t cave_address,
    std::uintptr_t return_address,
    const std::vector<std::uint8_t>& original,
    bool value) {
    Stub stub;
    stub.code = value ? std::vector<std::uint8_t>{0xB0, 0x01} : std::vector<std::uint8_t>{0x30, 0xC0};
    stub.code.insert(stub.code.end(), original.begin(), original.end());
    auto jump = EncodeRel32Jump(cave_address + stub.code.size(), return_address);
    stub.code.insert(stub.code.end(), jump.begin(), jump.end());
    return stub;
}

}  // namespace diplomacy
