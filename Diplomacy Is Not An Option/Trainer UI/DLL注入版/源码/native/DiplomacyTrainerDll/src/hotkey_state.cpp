#include "diplomacy/hotkey_state.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>

#include "diplomacy/generated/features.hpp"
#include "diplomacy/json_util.h"

namespace diplomacy {
namespace {

std::string UpperAscii(std::string_view value) {
    std::string out;
    out.reserve(value.size());
    for (const unsigned char ch : value) {
        if (!std::isspace(ch)) {
            out.push_back(static_cast<char>(std::toupper(ch)));
        }
    }
    return out;
}

std::vector<std::string> Split(std::string_view value, char delimiter) {
    std::vector<std::string> parts;
    std::size_t start = 0;
    while (start <= value.size()) {
        const std::size_t end = value.find(delimiter, start);
        if (end == std::string_view::npos) {
            parts.emplace_back(value.substr(start));
            break;
        }
        parts.emplace_back(value.substr(start, end - start));
        start = end + 1;
    }
    return parts;
}

std::wstring AsciiToWide(std::string_view value) {
    std::wstring out;
    out.reserve(value.size());
    for (const char ch : value) {
        out.push_back(static_cast<wchar_t>(ch));
    }
    return out;
}

std::string WideToUtf8(const std::wstring& value) {
    if (value.empty()) {
        return {};
    }
    const int size = WideCharToMultiByte(CP_UTF8, 0, value.c_str(), static_cast<int>(value.size()), nullptr, 0, nullptr, nullptr);
    std::string result(static_cast<std::size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, value.c_str(), static_cast<int>(value.size()), result.data(), size, nullptr, nullptr);
    return result;
}

std::wstring LocalSettingsPath() {
    DWORD override_required = GetEnvironmentVariableW(L"DIPLOMACY_TRAINER_SETTINGS_DIR", nullptr, 0);
    if (override_required != 0) {
        std::wstring override_root(override_required, L'\0');
        const DWORD written = GetEnvironmentVariableW(L"DIPLOMACY_TRAINER_SETTINGS_DIR", override_root.data(), override_required);
        if (written != 0 && written < override_required) {
            override_root.resize(written);
            CreateDirectoryW(override_root.c_str(), nullptr);
            if (!override_root.empty() && override_root.back() != L'\\' && override_root.back() != L'/') {
                override_root.push_back(L'\\');
            }
            return override_root + L"settings.json";
        }
    }

    DWORD required = GetEnvironmentVariableW(L"LOCALAPPDATA", nullptr, 0);
    std::wstring root;
    if (required != 0) {
        root.resize(required, L'\0');
        const DWORD written = GetEnvironmentVariableW(L"LOCALAPPDATA", root.data(), required);
        if (written != 0 && written < required) {
            root.resize(written);
        } else {
            root.clear();
        }
    }
    if (root.empty()) {
        wchar_t temp[MAX_PATH] = {};
        const DWORD length = GetTempPathW(static_cast<DWORD>(std::size(temp)), temp);
        root = length == 0 ? L"." : std::wstring(temp, length);
    }
    if (!root.empty() && root.back() != L'\\' && root.back() != L'/') {
        root.push_back(L'\\');
    }
    root += L"DiplomacyTrainer";
    CreateDirectoryW(root.c_str(), nullptr);
    return root + L"\\settings.json";
}

bool ParseKeyToken(const std::string& token, UINT& key) {
    if (token.size() == 1 && token[0] >= 'A' && token[0] <= 'Z') {
        key = static_cast<UINT>(token[0]);
        return true;
    }
    if (token.size() == 1 && token[0] >= '0' && token[0] <= '9') {
        key = static_cast<UINT>(token[0]);
        return true;
    }
    if (token.size() >= 2 && token[0] == 'F') {
        char* end = nullptr;
        const long number = std::strtol(token.c_str() + 1, &end, 10);
        if (end != token.c_str() + 1 && *end == '\0' && number >= 1 && number <= 24) {
            key = static_cast<UINT>(VK_F1 + number - 1);
            return true;
        }
    }
    return false;
}

bool ParseBinding(std::string_view raw, UINT& modifiers, UINT& key, std::string& normalized) {
    modifiers = 0;
    key = 0;

    const std::string compact = UpperAscii(raw);
    normalized.clear();
    if (compact.empty()) {
        return true;
    }

    bool ctrl = false;
    bool alt = false;
    bool shift = false;
    UINT parsed_key = 0;
    for (const std::string& token : Split(compact, '+')) {
        if (token.empty()) {
            return false;
        }
        if (token == "CTRL" || token == "CONTROL") {
            ctrl = true;
            continue;
        }
        if (token == "ALT") {
            alt = true;
            continue;
        }
        if (token == "SHIFT") {
            shift = true;
            continue;
        }
        if (parsed_key != 0 || !ParseKeyToken(token, parsed_key)) {
            return false;
        }
    }
    if (parsed_key == 0) {
        return false;
    }

    if (ctrl) {
        modifiers |= MOD_CONTROL;
    }
    if (alt) {
        modifiers |= MOD_ALT;
    }
    if (shift) {
        modifiers |= MOD_SHIFT;
    }
    key = parsed_key;

    std::vector<std::string> parts;
    if (ctrl) {
        parts.emplace_back("Ctrl");
    }
    if (alt) {
        parts.emplace_back("Alt");
    }
    if (shift) {
        parts.emplace_back("Shift");
    }
    if (key >= VK_F1 && key <= VK_F24) {
        parts.emplace_back("F" + std::to_string(key - VK_F1 + 1));
    } else {
        parts.emplace_back(std::string(1, static_cast<char>(key)));
    }

    for (std::size_t index = 0; index < parts.size(); ++index) {
        if (index != 0) {
            normalized += '+';
        }
        normalized += parts[index];
    }
    return true;
}

bool ContainsJsonKey(std::string_view json, std::string_view key) {
    return json.find("\"" + std::string(key) + "\"") != std::string_view::npos;
}

}  // namespace

HotkeyState::HotkeyState() {
    int registration_id = 100;
    for (const auto& row : generated::kHotkeyDefinitions) {
        HotkeyBinding binding;
        binding.action_id = row.id;
        binding.label_key = row.label_key;
        binding.display_name = row.display_name;
        binding.binding = row.default_binding;
        binding.global = row.global;
        binding.editable = row.editable;
        binding.status = row.status;
        binding.command = row.command;
        binding.target = row.target;
        binding.value = row.value;
        binding.registration_id = registration_id++;
        if (!ParseBinding(binding.binding, binding.modifiers, binding.key, binding.binding)) {
            binding.binding.clear();
            binding.modifiers = 0;
            binding.key = 0;
        }
        bindings_.push_back(std::move(binding));
    }
    Load();
}

const HotkeyBinding* HotkeyState::Find(std::string_view action_id) const {
    for (const auto& binding : bindings_) {
        if (binding.action_id == action_id) {
            return &binding;
        }
    }
    return nullptr;
}

std::vector<HotkeyBinding> HotkeyState::RegisterableBindings() const {
    std::vector<HotkeyBinding> out;
    for (const auto& binding : bindings_) {
        if (binding.key != 0) {
            out.push_back(binding);
        }
    }
    return out;
}

std::string HotkeyState::BindingJson(const HotkeyBinding& binding) const {
    std::ostringstream out;
    out << "{\"id\":" << JsonString(binding.action_id)
        << ",\"labelKey\":" << JsonString(binding.label_key)
        << ",\"displayName\":" << JsonString(binding.display_name)
        << ",\"binding\":" << JsonString(binding.binding)
        << ",\"global\":" << (binding.global ? "true" : "false")
        << ",\"editable\":" << (binding.editable ? "true" : "false")
        << ",\"status\":" << JsonString(binding.status)
        << ",\"command\":" << JsonString(binding.command)
        << ",\"target\":" << JsonString(binding.target)
        << ",\"value\":" << binding.value
        << ",\"registered\":" << (binding.key != 0 ? "true" : "false")
        << '}';
    return out.str();
}

std::string HotkeyState::ListJson() const {
    std::ostringstream out;
    out << "{\"settingsPath\":" << JsonString(SettingsPathUtf8())
        << ",\"hotkeys\":[";
    for (std::size_t index = 0; index < bindings_.size(); ++index) {
        if (index != 0) {
            out << ',';
        }
        out << BindingJson(bindings_[index]);
    }
    out << "]}";
    return out.str();
}

std::string HotkeyState::SettingsPathUtf8() const {
    return WideToUtf8(LocalSettingsPath());
}

HotkeySetResult HotkeyState::Set(std::string_view action_id, std::string_view binding) {
    return ApplyBinding(action_id, binding, true);
}

HotkeySetResult HotkeyState::Clear(std::string_view action_id) {
    return ApplyBinding(action_id, "", true);
}

HotkeySetResult HotkeyState::ApplyBinding(std::string_view action_id, std::string_view binding, bool save) {
    auto found = std::find_if(bindings_.begin(), bindings_.end(), [&](const HotkeyBinding& item) {
        return item.action_id == action_id;
    });
    if (found == bindings_.end()) {
        return {false, HotkeyError::UnknownAction, {}, "unknown hotkey action"};
    }
    if (!found->editable) {
        return {false, HotkeyError::UnsupportedBinding, {}, "hotkey action is not editable"};
    }

    UINT modifiers = 0;
    UINT key = 0;
    std::string normalized;
    if (!ParseBinding(binding, modifiers, key, normalized)) {
        return {false, HotkeyError::UnsupportedBinding, {}, "unsupported hotkey binding"};
    }

    if (key != 0) {
        for (const auto& item : bindings_) {
            if (item.action_id != found->action_id && item.key == key && item.modifiers == modifiers) {
                return {false, HotkeyError::Conflict, {}, "hotkey binding conflicts with " + item.action_id};
            }
        }
    }

    found->binding = normalized;
    found->modifiers = modifiers;
    found->key = key;
    if (save) {
        (void)Save();
    }
    return {true, HotkeyError::None, BindingJson(*found), "hotkey updated"};
}

void HotkeyState::Load() {
    const std::wstring path = LocalSettingsPath();
    std::ifstream in{std::filesystem::path(path)};
    if (!in) {
        return;
    }
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    const std::string_view hotkeys = ExtractJsonObject(text, "hotkeys");
    if (hotkeys.empty()) {
        return;
    }
    for (const auto& row : generated::kHotkeyDefinitions) {
        if (ContainsJsonKey(hotkeys, row.id)) {
            const std::string configured = ExtractJsonString(hotkeys, row.id);
            (void)ApplyBinding(row.id, configured, false);
        }
    }
}

bool HotkeyState::Save() const {
    const std::wstring path = LocalSettingsPath();
    std::ofstream out{std::filesystem::path(path), std::ios::trunc};
    if (!out) {
        return false;
    }
    out << "{\"hotkeys\":{";
    for (std::size_t index = 0; index < bindings_.size(); ++index) {
        if (index != 0) {
            out << ',';
        }
        out << JsonString(bindings_[index].action_id) << ':' << JsonString(bindings_[index].binding);
    }
    out << "}}\n";
    return true;
}

const char* HotkeyErrorCode(HotkeyError error) {
    switch (error) {
        case HotkeyError::UnknownAction:
            return "hotkey_unsupported";
        case HotkeyError::UnsupportedBinding:
            return "hotkey_unsupported";
        case HotkeyError::Conflict:
            return "hotkey_conflict";
        case HotkeyError::None:
        default:
            return "internal_error";
    }
}

}  // namespace diplomacy
