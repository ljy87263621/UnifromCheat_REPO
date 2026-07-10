#include "diplomacy/capture_hook_planner.h"

#include <cstring>

namespace diplomacy {

CaptureHookPlan BuildCaptureHookPlan(
    std::string feature_name,
    std::uint8_t* target,
    std::uint8_t* cave,
    const std::vector<std::uint8_t>& original,
    std::uint32_t overwrite_len,
    const std::vector<std::string>& capture_registers) {
    CaptureHookPlan plan;
    plan.stub = BuildCaptureStub(
        reinterpret_cast<std::uintptr_t>(cave),
        reinterpret_cast<std::uintptr_t>(target + overwrite_len),
        original,
        capture_registers);

    std::memcpy(cave, plan.stub.code.data(), plan.stub.code.size());

    plan.request.name = feature_name;
    plan.request.target = target;
    plan.request.cave = cave;
    plan.request.original = original;
    plan.request.overwrite_len = overwrite_len;

    for (const auto& slot : capture_registers) {
        plan.slot_bindings.push_back(CaptureSlotBinding{feature_name, slot, plan.stub.slot_addresses.at(slot)});
    }
    return plan;
}

}  // namespace diplomacy
