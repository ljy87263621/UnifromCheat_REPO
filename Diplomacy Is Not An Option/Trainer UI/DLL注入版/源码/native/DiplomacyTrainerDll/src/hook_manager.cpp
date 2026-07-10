#include "diplomacy/hook_manager.h"

#include <cstring>

#include <windows.h>

#include "diplomacy/stub_builder.h"

namespace diplomacy {
namespace {

HookResult Ok() {
    return HookResult{true, HookError::None, {}};
}

HookResult Fail(HookError error, std::string message) {
    return HookResult{false, error, std::move(message)};
}

bool MemoryEquals(const std::uint8_t* memory, const std::vector<std::uint8_t>& expected) {
    return std::memcmp(memory, expected.data(), expected.size()) == 0;
}

bool WriteBytes(std::uint8_t* target, const std::vector<std::uint8_t>& bytes) {
    DWORD old_protect = 0;
    if (!VirtualProtect(target, bytes.size(), PAGE_EXECUTE_READWRITE, &old_protect)) {
        return false;
    }
    std::memcpy(target, bytes.data(), bytes.size());
    FlushInstructionCache(GetCurrentProcess(), target, bytes.size());
    DWORD unused = 0;
    VirtualProtect(target, bytes.size(), old_protect, &unused);
    return true;
}

}  // namespace

HookResult HookManager::Enable(const HookRequest& request) {
    if (request.name.empty() || request.target == nullptr || request.cave == nullptr || request.original.empty() || request.overwrite_len < 5) {
        return Fail(HookError::InvalidRequest, "invalid hook request");
    }
    if (active_.contains(request.name)) {
        return Ok();
    }
    if (!MemoryEquals(request.target, request.original)) {
        return Fail(HookError::OriginalBytesMismatch, "target bytes do not match expected original bytes");
    }

    const auto patch = PatchJump(
        reinterpret_cast<std::uintptr_t>(request.target),
        reinterpret_cast<std::uintptr_t>(request.cave),
        request.overwrite_len);

    ActiveHook active;
    active.target = request.target;
    active.overwrite_len = request.overwrite_len;
    active.original_patch_region.assign(request.target, request.target + request.overwrite_len);

    if (!WriteBytes(request.target, patch)) {
        return Fail(HookError::ProtectFailed, "failed to write hook patch");
    }
    active_[request.name] = std::move(active);
    return Ok();
}

HookResult HookManager::Disable(const std::string& name) {
    const auto found = active_.find(name);
    if (found == active_.end()) {
        return Ok();
    }
    if (!WriteBytes(found->second.target, found->second.original_patch_region)) {
        return Fail(HookError::ProtectFailed, "failed to restore original bytes");
    }
    active_.erase(found);
    return Ok();
}

HookResult HookManager::DisableAll() {
    while (!active_.empty()) {
        const std::string name = active_.begin()->first;
        const auto result = Disable(name);
        if (!result.ok) {
            return result;
        }
    }
    return Ok();
}

bool HookManager::IsActive(const std::string& name) const {
    return active_.contains(name);
}

}  // namespace diplomacy
