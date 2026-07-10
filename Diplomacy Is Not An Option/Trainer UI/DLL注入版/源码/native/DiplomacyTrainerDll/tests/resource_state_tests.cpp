#include <cassert>
#include <cstdlib>
#include <cstdint>
#include <string_view>

#include <windows.h>

#include "diplomacy/generated/features.hpp"
#include "diplomacy/resource_state.h"

namespace {

const diplomacy::generated::ResourceDefinition& ResourceById(const char* id) {
    for (const auto& resource : diplomacy::generated::kResourceDefinitions) {
        if (std::string_view(resource.id) == id) {
            return resource;
        }
    }
    std::abort();
}

void TestResourceAddressUsesCapturedSlots() {
    int wood = 3773;
    const auto wood_address = reinterpret_cast<std::uintptr_t>(&wood);

    diplomacy::ResourceState state;
    state.UpdateCapture("wood", "rax", wood_address - 0x244);
    state.UpdateCapture("wood", "rdx", 0x200);

    const auto result = state.Read(ResourceById("wood"));
    assert(result.ok);
    assert(result.address == wood_address);
    assert(result.value == 3773);
}

void TestResourceReadExplainsMissingCapture() {
    diplomacy::ResourceState state;
    state.UpdateCapture("wood", "rax", 0x1000);

    const auto result = state.Read(ResourceById("wood"));
    assert(!result.ok);
    assert(result.error == diplomacy::ResourceReadError::MissingCapture);
}

void TestResourceReadUsesTrackedSlotAddresses() {
    int stone = 3583;
    const auto stone_address = reinterpret_cast<std::uintptr_t>(&stone);
    std::uintptr_t rdx_slot = stone_address - 0x344;
    std::uintptr_t rax_slot = 0x300;

    diplomacy::ResourceState state;
    state.TrackCaptureSlot("stone", "rdx", reinterpret_cast<std::uintptr_t>(&rdx_slot));
    state.TrackCaptureSlot("stone", "rax", reinterpret_cast<std::uintptr_t>(&rax_slot));

    const auto result = state.Read(ResourceById("stone"));
    assert(result.ok);
    assert(result.address == stone_address);
    assert(result.value == 3583);
}

void TestResourceWriteUsesCapturedSlots() {
    int wood = 3773;
    const auto wood_address = reinterpret_cast<std::uintptr_t>(&wood);

    diplomacy::ResourceState state;
    state.UpdateCapture("wood", "rax", wood_address - 0x244);
    state.UpdateCapture("wood", "rdx", 0x200);

    const auto result = state.Write(ResourceById("wood"), 4096);
    assert(result.ok);
    assert(result.address == wood_address);
    assert(result.value == 4096);
    assert(wood == 4096);
}

void TestSoulAndCoinUseResourceStateOffsets() {
    int resources[7] = {579, 1900, 3773, 3583, 3107, 503, 91};
    const auto base_address = reinterpret_cast<std::uintptr_t>(&resources[0]);
    const auto wood_address = reinterpret_cast<std::uintptr_t>(&resources[2]);
    const auto stone_address = reinterpret_cast<std::uintptr_t>(&resources[3]);
    const auto iron_address = reinterpret_cast<std::uintptr_t>(&resources[4]);

    const auto& soul_resource = ResourceById("soul");
    const auto& coin_resource = ResourceById("coin");
    assert(std::string_view(soul_resource.feature_name) == "resource_state");
    assert(std::string_view(coin_resource.feature_name) == "resource_state");
    assert(soul_resource.slot_count == 0);
    assert(coin_resource.slot_count == 0);
    assert(soul_resource.dynamic_offset == 0x18);
    assert(coin_resource.dynamic_offset == 0x14);

    diplomacy::ResourceState state;
    state.UpdateCapture("wood", "rax", wood_address - 0x244);
    state.UpdateCapture("wood", "rdx", 0x200);
    state.UpdateCapture("stone", "rdx", stone_address - 0x344);
    state.UpdateCapture("stone", "rax", 0x300);
    state.UpdateCapture("iron", "r10", iron_address - 0x444);
    state.UpdateCapture("iron", "rdx", 0x400);

    const auto soul_result = state.Read(soul_resource);
    assert(soul_result.ok);
    assert(soul_result.address == base_address + 0x18);
    assert(soul_result.value == 91);
    assert(std::string_view(soul_result.source) == "captured_address");

    const auto coin_result = state.Write(coin_resource, 777);
    assert(coin_result.ok);
    assert(coin_result.address == base_address + 0x14);
    assert(coin_result.value == 777);
    assert(std::string_view(coin_result.source) == "captured_address");
    assert(coin_result.retained);
    assert(resources[5] == 777);
}

void TestResourceStateReadyCheckDoesNotScanMemory() {
    int resources[7] = {579, 1900, 3773, 3583, 3107, 503, 91};
    const auto wood_address = reinterpret_cast<std::uintptr_t>(&resources[2]);
    const auto stone_address = reinterpret_cast<std::uintptr_t>(&resources[3]);
    const auto iron_address = reinterpret_cast<std::uintptr_t>(&resources[4]);

    diplomacy::ResourceState state;
    state.UpdateCapture("wood", "rax", wood_address - 0x244);
    state.UpdateCapture("wood", "rdx", 0x200);
    state.UpdateCapture("stone", "rdx", stone_address - 0x344);
    state.UpdateCapture("stone", "rax", 0x300);
    state.UpdateCapture("iron", "r10", iron_address - 0x444);
    state.UpdateCapture("iron", "rdx", 0x400);

    assert(!state.HasFeatureCapture("resource_state"));
    const auto soul_result = state.Read(ResourceById("soul"));
    assert(soul_result.ok);
    assert(state.HasFeatureCapture("resource_state"));
}

void TestResourceStateScanIgnoresUnreliableFoodCapture() {
    int resources[7] = {579, 1900, 3773, 3583, 3107, 503, 91};
    int stale_food = 660;
    const auto food_address = reinterpret_cast<std::uintptr_t>(&stale_food);
    const auto wood_address = reinterpret_cast<std::uintptr_t>(&resources[2]);
    const auto stone_address = reinterpret_cast<std::uintptr_t>(&resources[3]);
    const auto iron_address = reinterpret_cast<std::uintptr_t>(&resources[4]);

    diplomacy::ResourceState state;
    state.UpdateCapture("init", "r11", food_address - 0x244);
    state.UpdateCapture("init", "rdx", 0x200);
    state.UpdateCapture("wood", "rax", wood_address - 0x244);
    state.UpdateCapture("wood", "rdx", 0x200);
    state.UpdateCapture("stone", "rdx", stone_address - 0x344);
    state.UpdateCapture("stone", "rax", 0x300);
    state.UpdateCapture("iron", "r10", iron_address - 0x444);
    state.UpdateCapture("iron", "rdx", 0x400);

    const auto soul_result = state.Read(ResourceById("soul"));
    assert(soul_result.ok);
    assert(soul_result.value == 91);
}

void TestResourceStateFastPathUsesCapturedResourceAddresses() {
    int resources[7] = {579, 1900, 3773, 3583, 3107, 503, 91};
    const auto base_address = reinterpret_cast<std::uintptr_t>(&resources[0]);
    const auto wood_address = reinterpret_cast<std::uintptr_t>(&resources[2]);
    const auto iron_address = reinterpret_cast<std::uintptr_t>(&resources[4]);

    diplomacy::ResourceState state;
    state.UpdateCapture("wood", "rax", wood_address - 0x244);
    state.UpdateCapture("wood", "rdx", 0x200);
    state.UpdateCapture("iron", "r10", iron_address - 0x444);
    state.UpdateCapture("iron", "rdx", 0x400);

    const auto soul_result = state.Read(ResourceById("soul"));
    assert(soul_result.ok);
    assert(soul_result.address == base_address + 0x18);
    assert(soul_result.value == 91);
    assert(std::string_view(soul_result.source) == "captured_address");
}

void TestResourceStateScanFindsLargeCapturedHeapRegion() {
    auto* heap = static_cast<std::uint8_t*>(VirtualAlloc(nullptr, 64 * 1024 * 1024, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    assert(heap != nullptr);

    auto* resource_state = reinterpret_cast<int*>(heap + 0x100000);
    resource_state[0] = 579;
    resource_state[1] = 1900;
    resource_state[2] = 3773;
    resource_state[3] = 3583;
    resource_state[4] = 3107;
    resource_state[5] = 503;
    resource_state[6] = 91;

    auto* captured_wood = reinterpret_cast<int*>(heap + 0x2000000);
    auto* captured_stone = reinterpret_cast<int*>(heap + 0x3000000);
    auto* captured_iron = reinterpret_cast<int*>(heap + 0x3F00000);
    *captured_wood = 3773;
    *captured_stone = 3583;
    *captured_iron = 3107;

    diplomacy::ResourceState state;
    state.UpdateCapture("wood", "rax", reinterpret_cast<std::uintptr_t>(captured_wood) - 0x244);
    state.UpdateCapture("wood", "rdx", 0x200);
    state.UpdateCapture("stone", "rdx", reinterpret_cast<std::uintptr_t>(captured_stone) - 0x344);
    state.UpdateCapture("stone", "rax", 0x300);
    state.UpdateCapture("iron", "r10", reinterpret_cast<std::uintptr_t>(captured_iron) - 0x444);
    state.UpdateCapture("iron", "rdx", 0x400);

    const auto soul_result = state.Read(ResourceById("soul"));
    assert(soul_result.ok);
    assert(soul_result.address == reinterpret_cast<std::uintptr_t>(&resource_state[6]));
    assert(soul_result.value == 91);
    VirtualFree(heap, 0, MEM_RELEASE);
}

void TestResourceStateFallbackFindsSmallPrivateRegion() {
    auto* resource_heap = static_cast<std::uint8_t*>(VirtualAlloc(nullptr, 1024 * 1024, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    assert(resource_heap != nullptr);
    auto* capture_heap = static_cast<std::uint8_t*>(VirtualAlloc(nullptr, 96 * 1024 * 1024, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    assert(capture_heap != nullptr);

    auto* resource_state = reinterpret_cast<int*>(resource_heap + 0x2000);
    resource_state[0] = 581;
    resource_state[1] = 1901;
    resource_state[2] = 4441;
    resource_state[3] = 3332;
    resource_state[4] = 2223;
    resource_state[5] = 504;
    resource_state[6] = 92;

    auto* captured_wood = reinterpret_cast<int*>(capture_heap + 48 * 1024 * 1024);
    auto* captured_stone = reinterpret_cast<int*>(capture_heap + 56 * 1024 * 1024);
    auto* captured_iron = reinterpret_cast<int*>(capture_heap + 64 * 1024 * 1024);
    *captured_wood = 4441;
    *captured_stone = 3332;
    *captured_iron = 2223;

    diplomacy::ResourceState state;
    state.UpdateCapture("wood", "rax", reinterpret_cast<std::uintptr_t>(captured_wood) - 0x244);
    state.UpdateCapture("wood", "rdx", 0x200);
    state.UpdateCapture("stone", "rdx", reinterpret_cast<std::uintptr_t>(captured_stone) - 0x344);
    state.UpdateCapture("stone", "rax", 0x300);
    state.UpdateCapture("iron", "r10", reinterpret_cast<std::uintptr_t>(captured_iron) - 0x444);
    state.UpdateCapture("iron", "rdx", 0x400);

    const auto soul_result = state.Read(ResourceById("soul"));
    assert(soul_result.ok);
    assert(soul_result.address == reinterpret_cast<std::uintptr_t>(&resource_state[6]));
    assert(soul_result.value == 92);
    VirtualFree(capture_heap, 0, MEM_RELEASE);
    VirtualFree(resource_heap, 0, MEM_RELEASE);
}

}  // namespace

int main() {
    TestResourceAddressUsesCapturedSlots();
    TestResourceReadExplainsMissingCapture();
    TestResourceReadUsesTrackedSlotAddresses();
    TestResourceWriteUsesCapturedSlots();
    TestSoulAndCoinUseResourceStateOffsets();
    TestResourceStateReadyCheckDoesNotScanMemory();
    TestResourceStateScanIgnoresUnreliableFoodCapture();
    TestResourceStateFastPathUsesCapturedResourceAddresses();
    TestResourceStateScanFindsLargeCapturedHeapRegion();
    TestResourceStateFallbackFindsSmallPrivateRegion();
    return 0;
}
