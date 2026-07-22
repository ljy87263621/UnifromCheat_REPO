#pragma once

#include <string>
#include <string_view>
#include <vector>

#include <windows.h>

namespace diplomacy {

enum class HotkeyError {
    None,
    UnknownAction,
    UnsupportedBinding,
    Conflict,
};

struct HotkeyBinding {
    std::string action_id;
    std::string label_key;
    std::string display_name;
    std::string binding;
    std::string status;
    std::string command;
    std::string target;
    double value = 0.0;
    bool global = true;
    bool editable = true;
    UINT modifiers = 0;
    UINT key = 0;
    int registration_id = 0;
};

struct HotkeySetResult {
    bool ok = false;
    HotkeyError error = HotkeyError::None;
    std::string payload;
    std::string message;
};

class HotkeyState {
public:
    HotkeyState();

    const HotkeyBinding* Find(std::string_view action_id) const;
    std::vector<HotkeyBinding> RegisterableBindings() const;
    std::string ListJson() const;
    std::string SettingsPathUtf8() const;

    HotkeySetResult Set(std::string_view action_id, std::string_view binding);
    HotkeySetResult Clear(std::string_view action_id);

private:
    void Load();
    bool Save() const;
    HotkeySetResult ApplyBinding(std::string_view action_id, std::string_view binding, bool save);
    std::string BindingJson(const HotkeyBinding& binding) const;

    std::vector<HotkeyBinding> bindings_;
};

const char* HotkeyErrorCode(HotkeyError error);

}  // namespace diplomacy
