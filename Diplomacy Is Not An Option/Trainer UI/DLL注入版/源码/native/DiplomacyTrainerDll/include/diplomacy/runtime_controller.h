#pragma once

#include <atomic>
#include <cstdint>
#include <map>
#include <mutex>
#include <string>

#include <windows.h>

#include "diplomacy/hook_manager.h"
#include "diplomacy/ipc_server.h"
#include "diplomacy/logger.h"
#include "diplomacy/overlay_controller.h"
#include "diplomacy/pattern_resolver.h"
#include "diplomacy/resource_state.h"

namespace diplomacy {

class RuntimeController {
public:
    RuntimeController();
    ~RuntimeController();

    bool Start(HMODULE module, bool self_unload);
    void Stop();
    std::string HandleRequest(std::string_view line);
    void InjectCapturedSlotForTest(std::string feature_name, std::string slot_name, std::uintptr_t value);
    void InjectResolvedFeatureForTest(std::string feature_name, std::uintptr_t target_address);
    void InjectHookCaveForTest(std::string feature_name, std::uintptr_t cave_address);

    const std::wstring& PipeName() const;
    Logger& GetLogger();

private:
    std::string OkResponse(std::string_view id, std::string payload) const;
    std::string ErrorResponse(std::string_view id, std::string_view code, std::string_view message) const;
    std::string HealthPayload() const;
    std::string StatusPayload() const;
    std::string ResolvePayload();
    std::string ResolvedMapJson() const;
    std::string ActiveHookMapJson() const;
    std::string HookSetPayload(std::string_view line);
    std::string ResourceReadPayload(std::string_view line);
    std::string ResourceWritePayload(std::string_view line);
    std::string DebugResourcePayload(std::string_view line, bool write);
    std::string SetHookActive(const std::string& name, bool enabled);
    std::string WriteResourceValue(const std::string& name, std::int32_t value);
    void EnableStartupCaptureHooks();
    OverlayActionResult HandleOverlayAction(const OverlayActionRequest& request);
    std::string OverlaySnapshotText() const;
    void RefreshOverlaySnapshot();
    void ScheduleShutdown();
    void RestoreHooks();

    HMODULE module_ = nullptr;
    bool self_unload_ = false;
    DWORD pid_ = 0;
    std::atomic_bool started_{false};
    std::atomic_bool shutdown_scheduled_{false};
    bool module_loaded_ = false;
    std::uintptr_t module_base_ = 0;
    std::map<std::string, ResolvedFeature> resolved_;
    std::map<std::string, std::uintptr_t> test_targets_;
    std::map<std::string, std::uintptr_t> test_caves_;
    std::map<std::string, std::uint8_t*> owned_caves_;
    mutable std::mutex state_mutex_;
    HookManager hook_manager_;
    ResourceState resource_state_;
    Logger logger_;
    OverlayController overlay_;
    IpcServer ipc_;
};

}  // namespace diplomacy
