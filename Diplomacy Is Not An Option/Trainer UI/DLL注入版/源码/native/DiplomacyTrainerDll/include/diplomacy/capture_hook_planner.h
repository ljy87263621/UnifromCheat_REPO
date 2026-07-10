#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "diplomacy/hook_manager.h"
#include "diplomacy/stub_builder.h"

namespace diplomacy {

struct CaptureSlotBinding {
    std::string feature_name;
    std::string slot_name;
    std::uintptr_t slot_address = 0;
};

struct CaptureHookPlan {
    HookRequest request;
    Stub stub;
    std::vector<CaptureSlotBinding> slot_bindings;
};

CaptureHookPlan BuildCaptureHookPlan(
    std::string feature_name,
    std::uint8_t* target,
    std::uint8_t* cave,
    const std::vector<std::uint8_t>& original,
    std::uint32_t overwrite_len,
    const std::vector<std::string>& capture_registers);

}  // namespace diplomacy
