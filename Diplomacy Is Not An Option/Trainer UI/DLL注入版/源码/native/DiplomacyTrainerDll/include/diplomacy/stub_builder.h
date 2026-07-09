#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace diplomacy {

struct Stub {
    std::vector<std::uint8_t> code;
    std::map<std::string, std::uint32_t> slot_offsets;
    std::map<std::string, std::uintptr_t> slot_addresses;
};

std::vector<std::uint8_t> EncodeRel32Jump(std::uintptr_t source_address, std::uintptr_t target_address);
std::vector<std::uint8_t> PatchJump(std::uintptr_t source_address, std::uintptr_t target_address, std::uint32_t overwrite_len);

Stub BuildCaptureStub(
    std::uintptr_t cave_address,
    std::uintptr_t return_address,
    const std::vector<std::uint8_t>& original,
    const std::vector<std::string>& capture_registers);

Stub BuildInstantResearchStub(
    std::uintptr_t cave_address,
    std::uintptr_t return_address,
    const std::vector<std::uint8_t>& original);

Stub BuildForceXmm0FloatStub(
    std::uintptr_t cave_address,
    std::uintptr_t return_address,
    const std::vector<std::uint8_t>& original,
    float value);

Stub BuildForceBoolStub(
    std::uintptr_t cave_address,
    std::uintptr_t return_address,
    const std::vector<std::uint8_t>& original,
    bool value);

}  // namespace diplomacy
