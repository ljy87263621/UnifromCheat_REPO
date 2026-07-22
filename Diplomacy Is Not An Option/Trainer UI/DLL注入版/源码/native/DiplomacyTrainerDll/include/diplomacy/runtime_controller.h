#pragma once

#include <atomic>
#include <cstdint>
#include <map>
#include <mutex>
#include <string>
#include <vector>

#include <windows.h>

#include "diplomacy/hook_manager.h"
#include "diplomacy/hotkey_state.h"
#include "diplomacy/ipc_server.h"
#include "diplomacy/feature_param_state.h"
#include "diplomacy/logger.h"
#include "diplomacy/overlay_controller.h"
#include "diplomacy/pattern_resolver.h"
#include "diplomacy/resource_state.h"
#include "diplomacy/sponsor_activation.h"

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
    struct ResourceBatchItem {
        std::string name;
        std::int32_t value = 0;
    };

    struct ResourceBatchResult {
        bool ok = false;
        std::string error_code;
        std::string message;
        std::string payload;
        std::size_t applied = 0;
        std::size_t failed = 0;
    };

    std::string OkResponse(std::string_view id, std::string payload) const;
    std::string ErrorResponse(std::string_view id, std::string_view code, std::string_view message) const;
    std::string HealthPayload() const;
    std::string StatusPayload() const;
    std::string ResolvePayload();
    std::string ResolvedMapJson() const;
    std::string ActiveHookMapJson() const;
    std::string ManagedFeatureMapJson() const;
    std::string HookSetPayload(std::string_view line);
    std::string ResourceReadPayload(std::string_view line);
    std::string ResourceWritePayload(std::string_view line);
    ResourceBatchResult ResourceBatchWritePayload(std::string_view line);
    ResourceBatchResult WriteResourceBatchValues(const std::vector<ResourceBatchItem>& items);
    std::string DebugResourcePayload(std::string_view line, bool write);
    std::string FeatureParamGetPayload(std::string_view line);
    FeatureParamSetResult FeatureParamSetPayload(std::string_view line);
    FeatureParamSetResult SetFeatureParamState(const std::string& param_id, double value);
    std::string FeatureVerifyPayload(std::string_view line) const;
    std::string FeatureStatePayload(std::string_view line);
    std::string FeatureSetPayload(std::string_view line);
    std::string FeatureTickPayload();
    std::string UnitCurrentPayload();
    std::string UnitSetPayload(std::string_view line);
    std::string SponsorStatusPayload() const;
    std::string SponsorActivatePayload(std::string_view line);
    bool HasSponsorAccess() const;
    HotkeySetResult HotkeySetPayload(std::string_view line);
    HotkeySetResult HotkeyClearPayload(std::string_view line);
    std::string HotkeyTriggerPayload(std::string_view line);
    std::string SetManagedFeatureState(const std::string& name, bool enabled);
    bool IsManagedFeatureSupported(std::string_view name) const;
    bool TriggerHotkeyAction(std::string_view action_id, std::string& message);
    void ConfigureOverlayHotkeys();
    std::string SetHookActive(const std::string& name, bool enabled);
    std::string WriteResourceValue(const std::string& name, std::int32_t value);
    void EnableStartupCaptureHooks();
    OverlayActionResult HandleOverlayAction(const OverlayActionRequest& request);
    std::string OverlaySnapshotText() const;
    void RefreshOverlaySnapshot();
    void ScheduleShutdown();
    void RestoreHooks();
    std::string RestoreManagedFeatures();

    HMODULE module_ = nullptr;
    bool self_unload_ = false;
    DWORD pid_ = 0;
    std::atomic_bool started_{false};
    std::atomic_bool shutdown_scheduled_{false};
    bool module_loaded_ = false;
    std::uintptr_t module_base_ = 0;
    std::map<std::string, ResolvedFeature> resolved_;
    std::map<std::string, bool> managed_features_;
    std::map<std::string, std::uintptr_t> test_targets_;
    std::map<std::string, std::uintptr_t> test_caves_;
    std::map<std::string, std::uint8_t*> owned_caves_;
    mutable std::mutex state_mutex_;
    HookManager hook_manager_;
    FeatureParamState feature_params_;
    HotkeyState hotkeys_;
    ResourceState resource_state_;
    SponsorActivation sponsor_activation_;
    Logger logger_;
    OverlayController overlay_;
    IpcServer ipc_;
};

}  // namespace diplomacy
