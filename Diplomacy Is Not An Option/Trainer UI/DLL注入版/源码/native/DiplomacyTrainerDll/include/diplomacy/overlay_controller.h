#pragma once

#include <atomic>
#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include <windows.h>

#include "diplomacy/logger.h"

namespace diplomacy {

struct OverlayActionRequest {
    std::string command;
    std::string name;
    double value = 0.0;
    bool enabled = false;
    std::map<std::string, double> values;
};

struct OverlayActionResult {
    bool ok = false;
    std::string message;
};

using OverlayActionHandler = std::function<OverlayActionResult(const OverlayActionRequest&)>;

struct OverlayHotkeyBinding {
    int registration_id = 0;
    std::string action_id;
    std::string binding;
    UINT modifiers = 0;
    UINT key = 0;
};

class OverlayController {
public:
    explicit OverlayController(Logger& logger, OverlayActionHandler action_handler = {});
    ~OverlayController();

    bool Start(HMODULE module);
    void Stop();

    void Show();
    void Hide();
    void Toggle();
    void UpdateSnapshot(std::string text);
    void ConfigureHotkeys(std::vector<OverlayHotkeyBinding> bindings);
    void ToggleSection(std::string_view section);

    bool IsRunning() const;
    bool IsVisible() const;
    std::string StatusJson() const;

private:
    static LRESULT CALLBACK WindowProc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);

    void ThreadMain(HMODULE module);
    bool CreateOverlayWindow(HMODULE module);
    void DestroyOverlayWindow();
    void Paint(HWND hwnd);
    void PaintBuffered(HWND hwnd, HDC target_dc, const RECT& rect);
    void HandleMouseDown(int x, int y);
    void HandleMouseMove(int x, int y);
    void HandleMouseUp();
    void HandleMouseWheel(int delta);
    void HandleKeyDown(WPARAM key);
    void HandleChar(WPARAM ch);
    void OpenUnitEditorOnThread();
    void CloseUnitEditorOnThread();
    bool CreateUnitEditorWindow();
    void DestroyUnitEditorWindow();
    void PaintUnitEditor(HWND hwnd);
    void HandleUnitEditorMouseDown(int x, int y);
    void HandleUnitEditorMouseWheel(int delta);
    void HandleUnitEditorKeyDown(WPARAM key);
    void HandleUnitEditorChar(WPARAM ch);
    void RefreshUnitEditorState();
    void OpenSponsorUnlockOnThread();
    void CloseSponsorUnlockOnThread();
    bool CreateSponsorUnlockWindow();
    void DestroySponsorUnlockWindow();
    void PaintSponsorUnlock(HWND hwnd);
    void HandleSponsorUnlockMouseDown(int x, int y);
    void HandleSponsorUnlockChar(WPARAM ch);
    void RefreshSponsorState();
    void ActivateSponsor();
    void SyncOwnerVisibility();
    HWND FindOwnerWindow() const;
    void SetVisibleOnThread(bool visible);
    void ResizeOverlayOnThread(int scale_percent);
    void ApplyHotkeysOnThread();
    void ToggleSectionOnThread(std::string_view section);
    std::string SnapshotText() const;
    std::string HotkeySummary() const;
    void ApplyResourceValue(const std::string& name);
    void ApplyResourceBatchValues();
    void ApplyFeatureParam(const std::string& name);
    void ApplyUnitField(int field_id);

    Logger& logger_;
    OverlayActionHandler action_handler_;
    std::thread worker_;
    std::atomic_bool stop_requested_{false};
    std::atomic_bool running_{false};
    std::atomic_bool visible_{false};
    std::atomic_bool actual_visible_{false};
    std::atomic<DWORD> thread_id_{0};
    HWND window_ = nullptr;
    HWND unit_editor_window_ = nullptr;
    HWND sponsor_unlock_window_ = nullptr;
    HWND owner_window_ = nullptr;
    HINSTANCE window_instance_ = nullptr;
    std::wstring window_class_name_;
    std::wstring unit_editor_class_name_;
    std::wstring sponsor_unlock_class_name_;

    mutable std::mutex mutex_;
    std::string snapshot_ = "Diplomacy Trainer DLL\nRuntime starting...\nPress F10 to toggle this interactive panel.";
    std::string focused_resource_;
    std::string focused_parameter_;
    int focused_unit_field_ = 0;
    std::map<std::string, std::string> resource_inputs_;
    std::map<std::string, std::string> parameter_inputs_;
    std::map<int, std::string> unit_field_inputs_;
    std::string unit_editor_snapshot_;
    std::string sponsor_machine_code_;
    std::string sponsor_issuer_;
    std::string sponsor_message_ = "Sponsor access is not unlocked";
    std::string sponsor_key_input_;
    std::string last_message_;
    std::atomic_bool language_chinese_{false};
    std::atomic<int> overlay_scale_percent_{100};
    std::atomic<int> overlay_scroll_offset_{0};
    int unit_editor_scroll_offset_ = 0;
    bool sponsor_active_ = false;
    bool sponsor_key_focused_ = false;
    std::vector<OverlayHotkeyBinding> configured_hotkeys_;
    std::map<int, std::string> registered_hotkey_actions_;
    std::string hotkey_summary_ = "F10";
    bool resources_collapsed_ = true;
    bool parameters_collapsed_ = false;
    bool experimental_collapsed_ = true;
    bool resizing_overlay_ = false;
};

}  // namespace diplomacy
