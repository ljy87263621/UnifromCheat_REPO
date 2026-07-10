#pragma once

#include <atomic>
#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <thread>

#include <windows.h>

#include "diplomacy/logger.h"

namespace diplomacy {

struct OverlayActionRequest {
    std::string command;
    std::string name;
    int value = 0;
    bool enabled = false;
};

struct OverlayActionResult {
    bool ok = false;
    std::string message;
};

using OverlayActionHandler = std::function<OverlayActionResult(const OverlayActionRequest&)>;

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
    void HandleMouseWheel(int delta);
    void HandleKeyDown(WPARAM key);
    void HandleChar(WPARAM ch);
    void SyncOwnerVisibility();
    HWND FindOwnerWindow() const;
    void SetVisibleOnThread(bool visible);
    void ResizeOverlayOnThread(int scale_percent);
    std::string SnapshotText() const;
    void ApplyResourceValue(const std::string& name);

    Logger& logger_;
    OverlayActionHandler action_handler_;
    std::thread worker_;
    std::atomic_bool stop_requested_{false};
    std::atomic_bool running_{false};
    std::atomic_bool visible_{false};
    std::atomic_bool actual_visible_{false};
    std::atomic<DWORD> thread_id_{0};
    HWND window_ = nullptr;
    HWND owner_window_ = nullptr;
    HINSTANCE window_instance_ = nullptr;
    std::wstring window_class_name_;

    mutable std::mutex mutex_;
    std::string snapshot_ = "Diplomacy Trainer DLL\nRuntime starting...\nPress F10 to toggle this interactive panel.";
    std::string focused_resource_;
    std::map<std::string, std::string> resource_inputs_;
    std::string last_message_;
    std::atomic_bool language_chinese_{false};
    std::atomic<int> overlay_scale_percent_{100};
};

}  // namespace diplomacy
