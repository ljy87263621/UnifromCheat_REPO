#include <cassert>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <vector>

#include <windows.h>

#include "diplomacy/capture_hook_planner.h"
#include "diplomacy/hook_manager.h"
#include "diplomacy/stub_builder.h"

namespace {

using diplomacy::BuildCaptureStub;
using diplomacy::BuildForceBoolStub;
using diplomacy::BuildForceXmm0FloatStub;
using diplomacy::BuildInstantResearchStub;
using diplomacy::EncodeRel32Jump;
using diplomacy::PatchJump;

std::vector<std::uint8_t> Bytes(std::initializer_list<std::uint8_t> values) {
    return std::vector<std::uint8_t>(values);
}

void AssertBytesEqual(const std::vector<std::uint8_t>& actual, const std::vector<std::uint8_t>& expected) {
    assert(actual.size() == expected.size());
    for (std::size_t index = 0; index < expected.size(); ++index) {
        assert(actual[index] == expected[index]);
    }
}

void TestRel32JumpAndPatchBytes() {
    AssertBytesEqual(EncodeRel32Jump(0x1000, 0x1010), Bytes({0xE9, 0x0B, 0x00, 0x00, 0x00}));
    AssertBytesEqual(PatchJump(0x1000, 0x1010, 7), Bytes({0xE9, 0x0B, 0x00, 0x00, 0x00, 0x90, 0x90}));

    bool threw = false;
    try {
        (void)PatchJump(0x1000, 0x1010, 4);
    } catch (const std::invalid_argument&) {
        threw = true;
    }
    assert(threw);
}

void TestCaptureStubMatchesPythonLayout() {
    const auto stub = BuildCaptureStub(
        0x10000000,
        0x10000100,
        Bytes({0x45, 0x2B, 0x54, 0x13, 0x44}),
        {"r11", "rdx"});

    assert(stub.slot_offsets.at("r11") == 0);
    assert(stub.slot_offsets.at("rdx") == 8);
    assert(stub.slot_addresses.at("r11") == 0x10000018);
    assert(stub.slot_addresses.at("rdx") == 0x10000020);
    AssertBytesEqual(
        stub.code,
        Bytes({
            0x45, 0x2B, 0x54, 0x13, 0x44,
            0x4C, 0x89, 0x1D, 0x0C, 0x00, 0x00, 0x00,
            0x48, 0x89, 0x15, 0x0D, 0x00, 0x00, 0x00,
            0xE9, 0xE8, 0x00, 0x00, 0x00,
            0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
            0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        }));
}

void TestActionStubsMatchPythonBuilders() {
    const auto instant = BuildInstantResearchStub(0x2000, 0x2100, Bytes({0xF3, 0x41, 0x0F, 0x11, 0x06}));
    AssertBytesEqual(
        instant.code,
        Bytes({
            0x50, 0xB8, 0x00, 0x00, 0x80, 0x3F, 0x66, 0x0F, 0x6E, 0xC0, 0x58,
            0xF3, 0x41, 0x0F, 0x11, 0x06,
            0xE9, 0xEB, 0x00, 0x00, 0x00,
        }));

    const auto force_float = BuildForceXmm0FloatStub(0x3000, 0x3100, Bytes({0xF3, 0x0F, 0x11, 0x00}), 2.0f);
    AssertBytesEqual(
        force_float.code,
        Bytes({
            0x50, 0xB8, 0x00, 0x00, 0x00, 0x40, 0x66, 0x0F, 0x6E, 0xC0, 0x58,
            0xF3, 0x0F, 0x11, 0x00,
            0xE9, 0xEC, 0x00, 0x00, 0x00,
        }));

    const auto force_true = BuildForceBoolStub(0x4000, 0x4100, Bytes({0x84, 0xC0}), true);
    AssertBytesEqual(force_true.code, Bytes({0xB0, 0x01, 0x84, 0xC0, 0xE9, 0xF7, 0x00, 0x00, 0x00}));

    const auto force_false = BuildForceBoolStub(0x5000, 0x5100, Bytes({0x84, 0xC0}), false);
    AssertBytesEqual(force_false.code, Bytes({0x30, 0xC0, 0x84, 0xC0, 0xE9, 0xF7, 0x00, 0x00, 0x00}));
}

void TestHookManagerPatchesAndRestoresTestMemory() {
    auto* page = static_cast<std::uint8_t*>(VirtualAlloc(nullptr, 4096, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    assert(page != nullptr);
    std::memcpy(page, "\x01\x02\x03\x04\x05\x06\x07\x08", 8);

    diplomacy::HookManager manager;
    diplomacy::HookRequest request;
    request.name = "test";
    request.target = page;
    request.cave = page + 128;
    request.original = Bytes({0x01, 0x02, 0x03, 0x04, 0x05});
    request.overwrite_len = 7;

    const auto enabled = manager.Enable(request);
    assert(enabled.ok);
    assert(manager.IsActive("test"));
    assert(page[0] == 0xE9);
    assert(page[5] == 0x90);
    assert(page[6] == 0x90);

    const auto enabled_again = manager.Enable(request);
    assert(enabled_again.ok);

    const auto disabled = manager.Disable("test");
    assert(disabled.ok);
    assert(!manager.IsActive("test"));
    assert(std::memcmp(page, "\x01\x02\x03\x04\x05\x06\x07\x08", 8) == 0);

    const auto disabled_again = manager.Disable("test");
    assert(disabled_again.ok);

    VirtualFree(page, 0, MEM_RELEASE);
}

void TestHookManagerRejectsOriginalMismatch() {
    auto* page = static_cast<std::uint8_t*>(VirtualAlloc(nullptr, 4096, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    assert(page != nullptr);
    std::memcpy(page, "\x01\x02\x03\x04\x05", 5);

    diplomacy::HookManager manager;
    diplomacy::HookRequest request;
    request.name = "test";
    request.target = page;
    request.cave = page + 128;
    request.original = Bytes({0xAA, 0xBB, 0xCC, 0xDD, 0xEE});
    request.overwrite_len = 5;

    const auto result = manager.Enable(request);
    assert(!result.ok);
    assert(result.error == diplomacy::HookError::OriginalBytesMismatch);
    assert(page[0] == 0x01);

    VirtualFree(page, 0, MEM_RELEASE);
}

void TestCaptureHookPlannerBuildsRequestAndSlotBindings() {
    auto* page = static_cast<std::uint8_t*>(VirtualAlloc(nullptr, 4096, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    assert(page != nullptr);
    std::memcpy(page, "\x45\x2B\x54\x13\x44\x90\x90\x90", 8);

    auto* cave = page + 128;
    const auto plan = diplomacy::BuildCaptureHookPlan(
        "wood",
        page,
        cave,
        Bytes({0x45, 0x2B, 0x54, 0x13, 0x44}),
        5,
        {"rax", "rdx"});

    assert(plan.request.name == "wood");
    assert(plan.request.target == page);
    assert(plan.request.cave == cave);
    assert(plan.request.overwrite_len == 5);
    assert(plan.stub.code.size() > 5);
    assert(plan.slot_bindings.size() == 2);
    assert(plan.slot_bindings.at(0).feature_name == "wood");
    assert(plan.slot_bindings.at(0).slot_name == "rax");
    assert(plan.slot_bindings.at(0).slot_address == plan.stub.slot_addresses.at("rax"));
    assert(plan.slot_bindings.at(1).slot_name == "rdx");

    diplomacy::HookManager manager;
    const auto enabled = manager.Enable(plan.request);
    assert(enabled.ok);
    assert(page[0] == 0xE9);
    const auto disabled = manager.DisableAll();
    assert(disabled.ok);
    assert(std::memcmp(page, "\x45\x2B\x54\x13\x44", 5) == 0);

    VirtualFree(page, 0, MEM_RELEASE);
}

}  // namespace

int main() {
    TestRel32JumpAndPatchBytes();
    TestCaptureStubMatchesPythonLayout();
    TestActionStubsMatchPythonBuilders();
    TestHookManagerPatchesAndRestoresTestMemory();
    TestHookManagerRejectsOriginalMismatch();
    TestCaptureHookPlannerBuildsRequestAndSlotBindings();
    return 0;
}
