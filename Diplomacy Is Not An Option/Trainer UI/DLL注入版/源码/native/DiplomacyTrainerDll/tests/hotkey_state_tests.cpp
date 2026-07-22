#include "diplomacy/hotkey_state.h"

#include <iostream>
#include <iterator>
#include <string>

#include <windows.h>

namespace {

int Fail(const char* message) {
    std::cerr << message << '\n';
    return 1;
}

}  // namespace

int main() {
    wchar_t temp[MAX_PATH] = {};
    if (GetTempPathW(static_cast<DWORD>(std::size(temp)), temp) == 0) {
        return Fail("GetTempPathW failed");
    }
    std::wstring settings_dir = std::wstring(temp)
        + L"DiplomacyTrainerHotkeyTests-"
        + std::to_wstring(GetCurrentProcessId());
    CreateDirectoryW(settings_dir.c_str(), nullptr);
    SetEnvironmentVariableW(L"DIPLOMACY_TRAINER_SETTINGS_DIR", settings_dir.c_str());

    diplomacy::HotkeyState state;
    const auto* toggle = state.Find("overlay.toggle");
    if (toggle == nullptr || toggle->binding != "F10" || toggle->key == 0) {
        std::cerr << state.ListJson() << '\n';
        return Fail("overlay.toggle default F10 binding missing");
    }

    const auto set = state.Set("overlay.show", "Ctrl+Alt+F9");
    if (!set.ok) {
        return Fail("Ctrl+Alt+F9 should be accepted");
    }
    const auto* show = state.Find("overlay.show");
    if (show == nullptr || show->binding != "Ctrl+Alt+F9" || show->key == 0) {
        return Fail("overlay.show binding was not stored");
    }

    const auto conflict = state.Set("overlay.hide", "Ctrl+Alt+F9");
    if (conflict.ok || conflict.error != diplomacy::HotkeyError::Conflict) {
        return Fail("duplicate hotkey should be rejected as conflict");
    }

    const auto unsupported = state.Set("overlay.hide", "Mouse4");
    if (unsupported.ok || unsupported.error != diplomacy::HotkeyError::UnsupportedBinding) {
        return Fail("unsupported hotkey should be rejected");
    }

    const auto cleared = state.Clear("overlay.show");
    if (!cleared.ok || state.Find("overlay.show")->key != 0) {
        return Fail("clear should remove registration key");
    }

    return 0;
}
