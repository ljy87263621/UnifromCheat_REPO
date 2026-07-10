#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace diplomacy {

enum class HookError {
    None,
    InvalidRequest,
    OriginalBytesMismatch,
    ProtectFailed,
};

struct HookResult {
    bool ok = false;
    HookError error = HookError::None;
    std::string message;
};

struct HookRequest {
    std::string name;
    std::uint8_t* target = nullptr;
    std::uint8_t* cave = nullptr;
    std::vector<std::uint8_t> original;
    std::uint32_t overwrite_len = 0;
};

class HookManager {
public:
    HookResult Enable(const HookRequest& request);
    HookResult Disable(const std::string& name);
    HookResult DisableAll();
    bool IsActive(const std::string& name) const;

private:
    struct ActiveHook {
        std::uint8_t* target = nullptr;
        std::vector<std::uint8_t> original_patch_region;
        std::uint32_t overwrite_len = 0;
    };

    std::map<std::string, ActiveHook> active_;
};

}  // namespace diplomacy
