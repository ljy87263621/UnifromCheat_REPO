#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace diplomacy::generated {

inline constexpr const wchar_t* kProcessName = L"Diplomacy is Not an Option.exe";
inline constexpr const char* kProcessNameUtf8 = "Diplomacy is Not an Option.exe";
inline constexpr const char* kModuleName = "lib_burst_generated.dll";
inline constexpr const wchar_t* kPipePrefix = L"\\\\.\\pipe\\DiplomacyTrainerDll.";
inline constexpr const char* kRuntimeVersion = "0.1.0";

enum class FeatureKind {
    Capture,
    InstantResearch,
    ForceXmm0Float,
    ForceFloatStore,
    ForceBool,
};

struct FeatureSpec {
    const char* name;
    const char* label;
    FeatureKind kind;
    std::uint32_t rva_hint;
    const char* original_hex;
    const char* signature;
    std::uint32_t signature_start_rva;
    std::uint32_t anchor_offset;
    std::uint32_t overwrite_len;
    std::array<const char*, 4> capture_registers;
    std::size_t capture_register_count;
    bool allow_ambiguous;
    bool has_candidate_index;
    int candidate_index;
    bool has_patch_float;
    double patch_float;
    bool has_patch_bool;
    bool patch_bool;
};

struct HookDefinition {
    const char* id;
    const char* label_key;
    const char* description_key;
    std::uint32_t rva;
    const char* risk;
};

struct ResourceDefinition {
    const char* id;
    const char* label_key;
    const char* feature_name;
    std::array<const char*, 4> slots;
    std::size_t slot_count;
    std::uint32_t dynamic_offset;
    std::uint32_t constant_offset;
};

inline constexpr std::array<FeatureSpec, 9> kFeatureSpecs = {
    FeatureSpec{"food", "Food capture", FeatureKind::Capture, 0x26B149u, "45 2B 54 13 44", "0F AF D0 41 01 D2 49 63 D2 66 41 0F 3A 16 D2 03 45 2B 54 13 44 48 63 51 40 4C 8B 81 E0 00 00 00 4D 8B 58 08 4D 8B 40 10 49 8B 3C D3 48 C1 E2 04", 0x26B139u, 16u, 5u, { "r11", "rdx", "", "" }, 2u, false, false, -1, false, 0.0, false, false},
    FeatureSpec{"wood", "Wood capture", FeatureKind::Capture, 0x1BE8C6u, "44 8B 6C 10 44", "41 7C 45 0F B7 C0 41 0F AF D0 44 01 CA 48 63 D2 44 8B 6C 10 44 48 63 41 18 48 8B 91 80 00 00 00 4C 8B 42 08 4C 8B 52 10 4D 8B 0C C0 48 C1 E0 04", 0x1BE8B6u, 16u, 5u, { "rax", "rdx", "", "" }, 2u, true, true, 0, false, 0.0, false, false},
    FeatureSpec{"stone", "Stone capture", FeatureKind::Capture, 0x1BE9A3u, "44 8B 64 02 44", "00 00 45 0F B7 C9 45 0F AF C1 41 01 C0 49 63 C0 44 8B 64 02 44 48 63 41 20 48 8B 91 A0 00 00 00 4C 8B 42 08 48 8B 52 10 4D 8B 14 C0 48 C1 E0 04", 0x1BE993u, 16u, 5u, { "rdx", "rax", "", "" }, 2u, true, true, 0, false, 0.0, false, false},
    FeatureSpec{"iron", "Iron capture", FeatureKind::Capture, 0x26B069u, "45 2B 4C 12 44", "0F AF C8 41 01 D1 49 63 D1 66 41 0F 3A 16 D1 02 45 2B 4C 12 44 48 63 51 28 4C 8B 81 C0 00 00 00 4D 8B 50 08 4D 8B 40 10 49 8B 34 D2 48 C1 E2 04", 0x26B059u, 16u, 5u, { "r10", "rdx", "", "" }, 2u, false, false, -1, false, 0.0, false, false},
    FeatureSpec{"crystal", "Crystal capture", FeatureKind::Capture, 0x20CF0Bu, "66 0F D6 44 18 44", "40 66 41 0F 6E C9 66 0F 3A 22 CA 01 66 0F FE C1 66 0F D6 44 18 44 89 74 18 4C 5B 5F 5E 41 5C 41 5E 41 5F 5D C3 55 41 57 41 56 41 54 56 57 53 48", 0x20CEFBu, 16u, 6u, { "rax", "rbx", "", "" }, 2u, true, true, 0, false, 0.0, false, false},
    FeatureSpec{"coin", "Coin capture", FeatureKind::Capture, 0x22960Bu, "66 0F D6 44 18 44", "40 66 41 0F 6E C9 66 0F 3A 22 CA 01 66 0F FE C1 66 0F D6 44 18 44 89 74 18 4C 5B 5F 5E 41 5C 41 5E 41 5F 5D C3 55 41 57 41 56 41 54 56 57 53 48", 0x2295FBu, 16u, 6u, { "rax", "rbx", "", "" }, 2u, true, true, 3, false, 0.0, false, false},
    FeatureSpec{"init", "Init", FeatureKind::Capture, 0x26B149u, "45 2B 54 13 44", "0F AF D0 41 01 D2 49 63 D2 66 41 0F 3A 16 D2 03 45 2B 54 13 44 48 63 51 40 4C 8B 81 E0 00 00 00 4D 8B 58 08 4D 8B 40 10 49 8B 3C D3 48 C1 E2 04", 0x26B139u, 16u, 5u, { "r11", "rdx", "", "" }, 2u, false, false, -1, false, 0.0, false, false},
    FeatureSpec{"research_read", "Research progress capture", FeatureKind::Capture, 0x6D9D1Fu, "F3 41 0F 11 06", "0F 10 00 F3 0F 59 06 F3 0F 5E C1 F3 41 0F 58 06 F3 41 0F 11 06 48 8B BE 90 00 00 00 44 0F B6 BE 88 00 00 00 45 84 FF 0F 85 B4 00 00 00 48 8B 46", 0x6D9D0Fu, 16u, 5u, { "r14", "", "", "" }, 1u, true, true, 0, false, 0.0, false, false},
    FeatureSpec{"research_instant", "Instant research", FeatureKind::InstantResearch, 0x6D9D1Fu, "F3 41 0F 11 06", "0F 10 00 F3 0F 59 06 F3 0F 5E C1 F3 41 0F 58 06 F3 41 0F 11 06 48 8B BE 90 00 00 00 44 0F B6 BE 88 00 00 00 45 84 FF 0F 85 B4 00 00 00 48 8B 46", 0x6D9D0Fu, 16u, 5u, { "", "", "", "" }, 0u, true, true, 0, false, 0.0, false, false}
};

inline constexpr std::array<HookDefinition, 5> kHookDefinitions = {
    HookDefinition{"init", "init", "initDesc", 0x26B149u, "low"},
    HookDefinition{"wood", "wood", "resourceCaptureDesc", 0x1BE8C6u, "low"},
    HookDefinition{"stone", "stone", "resourceCaptureDesc", 0x1BE9A3u, "low"},
    HookDefinition{"iron", "iron", "resourceCaptureDesc", 0x26B069u, "low"},
    HookDefinition{"research_instant", "researchInstant", "researchInstantDesc", 0x6D9D1Fu, "medium"}
};

inline constexpr std::array<ResourceDefinition, 6> kResourceDefinitions = {
    ResourceDefinition{"food", "food", "init", { "r11", "rdx", "", "" }, 2u, 0x44u, 0x0u},
    ResourceDefinition{"wood", "wood", "wood", { "rax", "rdx", "", "" }, 2u, 0x44u, 0x0u},
    ResourceDefinition{"stone", "stone", "stone", { "rdx", "rax", "", "" }, 2u, 0x44u, 0x0u},
    ResourceDefinition{"iron", "iron", "iron", { "r10", "rdx", "", "" }, 2u, 0x44u, 0x0u},
    ResourceDefinition{"crystal", "crystal", "resource_state", { "", "", "", "" }, 0u, 0x18u, 0x0u},
    ResourceDefinition{"coin", "coin", "resource_state", { "", "", "", "" }, 0u, 0x14u, 0x0u}
};

}  // namespace diplomacy::generated
