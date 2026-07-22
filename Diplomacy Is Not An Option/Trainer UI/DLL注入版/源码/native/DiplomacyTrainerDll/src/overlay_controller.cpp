#include "diplomacy/overlay_controller.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <optional>
#include <sstream>
#include <string_view>
#include <vector>

#include "diplomacy/generated/features.hpp"
#include "diplomacy/json_util.h"

#include <windowsx.h>

namespace diplomacy {

namespace {

constexpr const wchar_t* kWindowClassName = L"DiplomacyTrainerOverlayWindow";
constexpr UINT_PTR kRefreshTimerId = 1;
constexpr UINT kRefreshMessage = WM_APP + 9;
constexpr UINT kShowMessage = WM_APP + 10;
constexpr UINT kHideMessage = WM_APP + 11;
constexpr UINT kToggleMessage = WM_APP + 12;
constexpr UINT kHotkeysChangedMessage = WM_APP + 13;
constexpr UINT kToggleSectionMessage = WM_APP + 14;
constexpr UINT kUnitEditorRefreshMessage = WM_APP + 15;
constexpr int kOverlayWidth = 900;
constexpr int kOverlayHeight = 680;
constexpr int kUnitEditorWidth = 760;
constexpr int kUnitEditorHeight = 720;
constexpr int kUnitEditorMinWidth = 640;
constexpr int kUnitEditorMinHeight = 480;
constexpr int kSponsorUnlockWidth = 700;
constexpr int kSponsorUnlockHeight = 390;
constexpr int kCornerRadius = 8;
constexpr int kMinOverlayScalePercent = 80;
constexpr int kMaxOverlayScalePercent = 300;
constexpr int kContentTop = 150;
constexpr int kContentBottom = 604;
constexpr int kSectionGap = 12;
constexpr int kUnitEditorRowsTop = 150;
constexpr int kUnitEditorFooterHeight = 64;
constexpr int kUnitEditorRowHeight = 54;

struct NamedState {
    std::string name;
    bool active = false;
};

struct UnitFieldView {
    int id = 0;
    std::string name;
    std::string label;
    std::string value = "0";
    bool available = false;
    bool editable = false;
};

struct UnitEditorView {
    bool ok = false;
    bool available = false;
    std::string reason = "-";
    std::string selection_count = "0";
    std::string unit_count = "0";
    std::string object_id = "-";
    std::vector<UnitFieldView> fields;
};

struct SnapshotView {
    std::string pid = "-";
    std::string pipe = "-";
    std::string module = "-";
    std::string resolved = "-";
    std::string resource_state = "-";
    std::string safety = "Overlay accepts resource value input; Apply writes one resource, Apply all writes ready resources.";
    std::vector<NamedState> hooks;
    std::vector<NamedState> managed_features;
    std::vector<NamedState> resources;
    std::map<std::string, std::string> resource_values;
    std::map<std::string, std::string> parameter_values;
    std::map<std::string, std::string> parameter_states;
};

struct UiText {
    const wchar_t* subtitle;
    const wchar_t* mode_label;
    const wchar_t* mode_value;
    const wchar_t* hotkey_label;
    const wchar_t* language_label;
    const wchar_t* language_value;
    const wchar_t* pid_label;
    const wchar_t* module_label;
    const wchar_t* resolved_label;
    const wchar_t* resource_label;
    const wchar_t* loaded;
    const wchar_t* not_loaded;
    const wchar_t* ready;
    const wchar_t* waiting;
    const wchar_t* resources_title;
    const wchar_t* name_header;
    const wchar_t* current_header;
    const wchar_t* new_value_header;
    const wchar_t* apply;
    const wchar_t* apply_all;
    const wchar_t* features_title;
    const wchar_t* parameters_title;
    const wchar_t* experimental_title;
    const wchar_t* interface_title;
    const wchar_t* signature_gate;
    const wchar_t* show_details;
    const wchar_t* hide_details;
    const wchar_t* scroll_hint;
    const wchar_t* resource_write_hint;
    const wchar_t* parameter_hint;
    const wchar_t* experimental_hint;
    const wchar_t* resize_hint;
    const wchar_t* research_on;
    const wchar_t* research_off;
    const wchar_t* click_to_toggle;
    const wchar_t* log_title;
    const wchar_t* no_logs;
    const wchar_t* exit_label;
    const wchar_t* footer;
};

const UiText& Text(bool chinese) {
    static constexpr UiText english{
        L"Injected Native Overlay | F10",
        L"MODE",
        L"INTERACTIVE",
        L"HOTKEY",
        L"LANG",
        L"English",
        L"PID",
        L"MODULE",
        L"RESOLVED",
        L"RESOURCE",
        L"loaded",
        L"not loaded",
        L"ready",
        L"waiting",
        L"Resource Editor",
        L"Name",
        L"Current",
        L"New value",
        L"Apply",
        L"Apply all",
        L"Multipliers",
        L"Stored parameters",
        L"Experimental Hooks",
        L"Locked interfaces",
        L"signature gate",
        L"Show",
        L"Hide",
        L"Scroll for more",
        L"Apply writes current resource inputs.",
        L"Managed ECS multipliers apply through the runtime bridge.",
        L"Unverified hooks stay locked behind signature gates.",
        L"Drag corner to resize",
        L"Instant Research ON",
        L"Instant Research OFF",
        L"Click to toggle",
        L"Log",
        L"No log entries yet",
        L"Exit Trainer",
        L"Native interactive overlay | scroll content | drag bottom-right corner to resize",
    };
    static constexpr UiText zh{
        L"\u6ce8\u5165\u5f0f\u539f\u751f\u60ac\u6d6e\u7a97 | F10",
        L"\u6a21\u5f0f",
        L"\u4ea4\u4e92",
        L"\u70ed\u952e",
        L"\u8bed\u8a00",
        L"\u4e2d\u6587",
        L"PID",
        L"\u6a21\u5757",
        L"\u5df2\u89e3\u6790",
        L"\u8d44\u6e90",
        L"\u5df2\u52a0\u8f7d",
        L"\u672a\u52a0\u8f7d",
        L"\u5c31\u7eea",
        L"\u7b49\u5f85",
        L"\u8d44\u6e90\u4fee\u6539",
        L"\u540d\u79f0",
        L"\u5f53\u524d",
        L"\u76ee\u6807\u503c",
        L"\u5199\u5165",
        L"\u5168\u90e8\u5199\u5165",
        L"\u500d\u7387\u53c2\u6570",
        L"\u5df2\u4fdd\u5b58\u53c2\u6570",
        L"\u5b9e\u9a8c\u529f\u80fd",
        L"\u9501\u5b9a\u63a5\u53e3",
        L"\u7b7e\u540d\u95e8\u63a7",
        L"\u5c55\u5f00",
        L"\u6536\u8d77",
        L"\u6eda\u52a8\u67e5\u770b\u66f4\u591a",
        L"Apply \u5199\u5165\u5f53\u524d\u8d44\u6e90\u8f93\u5165",
        L"Managed ECS \u500d\u7387\u901a\u8fc7 runtime bridge \u751f\u6548",
        L"\u672a\u9a8c\u8bc1 Hook \u4fdd\u6301\u7b7e\u540d\u95e8\u63a7",
        L"\u62d6\u52a8\u53f3\u4e0b\u89d2\u7f29\u653e",
        L"\u77ac\u95f4\u7814\u7a76 \u5f00",
        L"\u77ac\u95f4\u7814\u7a76 \u5173",
        L"\u70b9\u51fb\u5207\u6362",
        L"\u65e5\u5fd7",
        L"\u6682\u65e0\u65e5\u5fd7",
        L"\u9000\u51fa\u4fee\u6539\u5668",
        L"\u539f\u751f\u4ea4\u4e92\u60ac\u6d6e\u7a97 | \u6eda\u52a8\u5185\u5bb9 | \u62d6\u52a8\u53f3\u4e0b\u89d2\u7f29\u653e",
    };
    return chinese ? zh : english;
}

bool StartsWith(std::string_view text, std::string_view prefix) {
    return text.size() >= prefix.size() && text.substr(0, prefix.size()) == prefix;
}

std::string ValueAfter(std::string_view text, std::string_view prefix) {
    if (!StartsWith(text, prefix)) {
        return {};
    }
    return std::string(text.substr(prefix.size()));
}

std::vector<std::string> SplitLines(std::string_view text) {
    std::vector<std::string> lines;
    std::size_t start = 0;
    while (start <= text.size()) {
        const std::size_t end = text.find('\n', start);
        if (end == std::string_view::npos) {
            lines.emplace_back(text.substr(start));
            break;
        }
        lines.emplace_back(text.substr(start, end - start));
        start = end + 1;
    }
    return lines;
}

std::vector<NamedState> ParseNamedStates(std::string_view line, std::string_view prefix) {
    std::vector<NamedState> states;
    if (!StartsWith(line, prefix)) {
        return states;
    }

    std::string_view tail = line.substr(prefix.size());
    while (!tail.empty()) {
        const std::size_t first = tail.find_first_not_of(' ');
        if (first == std::string_view::npos) {
            break;
        }
        tail.remove_prefix(first);
        const std::size_t token_end = tail.find(' ');
        const std::string_view token = token_end == std::string_view::npos ? tail : tail.substr(0, token_end);
        const std::size_t equals = token.find('=');
        if (equals != std::string_view::npos) {
            const std::string_view value = token.substr(equals + 1);
            states.push_back({
                std::string(token.substr(0, equals)),
                value == "ON" || value == "ready",
            });
        }
        if (token_end == std::string_view::npos) {
            break;
        }
        tail.remove_prefix(token_end + 1);
    }
    return states;
}

std::map<std::string, std::string> ParseNamedValues(std::string_view line, std::string_view prefix) {
    std::map<std::string, std::string> values;
    if (!StartsWith(line, prefix)) {
        return values;
    }

    std::string_view tail = line.substr(prefix.size());
    while (!tail.empty()) {
        const std::size_t first = tail.find_first_not_of(' ');
        if (first == std::string_view::npos) {
            break;
        }
        tail.remove_prefix(first);
        const std::size_t token_end = tail.find(' ');
        const std::string_view token = token_end == std::string_view::npos ? tail : tail.substr(0, token_end);
        const std::size_t equals = token.find('=');
        if (equals != std::string_view::npos) {
            values[std::string(token.substr(0, equals))] = std::string(token.substr(equals + 1));
        }
        if (token_end == std::string_view::npos) {
            break;
        }
        tail.remove_prefix(token_end + 1);
    }
    return values;
}

bool StateActive(const std::vector<NamedState>& states, std::string_view name) {
    for (const auto& state : states) {
        if (state.name == name) {
            return state.active;
        }
    }
    return false;
}

SnapshotView ParseSnapshot(const std::string& snapshot) {
    SnapshotView view;
    for (const std::string& line : SplitLines(snapshot)) {
        if (const std::string value = ValueAfter(line, "PID: "); !value.empty()) {
            view.pid = value;
        } else if (const std::string value = ValueAfter(line, "Pipe: "); !value.empty()) {
            view.pipe = value;
        } else if (const std::string value = ValueAfter(line, "Module: "); !value.empty()) {
            view.module = value;
        } else if (const std::string value = ValueAfter(line, "Resolved: "); !value.empty()) {
            view.resolved = value;
        } else if (const std::string value = ValueAfter(line, "ResourceState: "); !value.empty()) {
            view.resource_state = value;
        } else if (StartsWith(line, "Hooks:")) {
            view.hooks = ParseNamedStates(line, "Hooks:");
        } else if (StartsWith(line, "ManagedFeatures:")) {
            view.managed_features = ParseNamedStates(line, "ManagedFeatures:");
        } else if (StartsWith(line, "Resources:")) {
            view.resources = ParseNamedStates(line, "Resources:");
        } else if (StartsWith(line, "ResourceValues:")) {
            view.resource_values = ParseNamedValues(line, "ResourceValues:");
        } else if (StartsWith(line, "Params:")) {
            view.parameter_values = ParseNamedValues(line, "Params:");
        } else if (StartsWith(line, "ParamStates:")) {
            view.parameter_states = ParseNamedValues(line, "ParamStates:");
        } else if (line.find("Overlay accepts resource value input") != std::string::npos) {
            view.safety = line;
        }
    }

    if (view.resources.empty()) {
        const bool ready = view.resource_state.find("ready") != std::string::npos;
        view.resources = {
            {"food", ready},
            {"wood", ready},
            {"stone", ready},
            {"iron", ready},
            {"soul", ready},
            {"coin", ready},
        };
    }
    return view;
}

std::vector<std::string> ResourceOrder() {
    std::vector<std::string> out;
    for (const auto& resource : generated::kResourceDefinitions) {
        out.emplace_back(resource.id);
    }
    return out;
}

std::vector<std::string> ParameterOrder() {
    std::vector<std::string> out;
    for (const auto& parameter : generated::kFeatureParamDefinitions) {
        out.emplace_back(parameter.id);
    }
    return out;
}

std::vector<std::string> ExpansionInterfaceOrder() {
    std::vector<std::string> out;
    for (const auto& expansion : generated::kExpansionDefinitions) {
        if (std::string_view(expansion.id) == "sandbox_mode") {
            continue;
        }
        if (std::string_view(expansion.status) == "experimental"
            || std::string_view(expansion.status) == "needs-signature"
            || std::string_view(expansion.status) == "internal-first") {
            out.emplace_back(expansion.id);
        }
    }
    return out;
}

bool IsManagedExpansionInterface(std::string_view name) {
    for (const auto& expansion : generated::kExpansionDefinitions) {
        if (name != expansion.id || expansion.hook_feature_name_count == 0) {
            continue;
        }
        return std::string_view(expansion.external_strategy) == "managed_semantic_ecs_bridge"
            || std::string_view(expansion.external_strategy) == "managed_native_sandbox_cheat_proxy"
            || std::string_view(expansion.external_strategy) == "managed_auto_sandbox_cheat_proxy";
    }
    return false;
}

std::wstring ManagedExpansionStateLabel(bool active, bool chinese) {
    if (!chinese) {
        return active ? L"managed ON" : L"managed off";
    }
    return active ? L"\u5df2\u63a5\u7ba1 \u5f00" : L"\u5df2\u63a5\u7ba1 \u5173";
}

std::wstring AsciiToWide(std::string_view value) {
    return std::wstring(value.begin(), value.end());
}

std::string ExtractFlatJsonString(std::string_view json, std::string_view key) {
    return ExtractJsonString(json, key);
}

std::string ExtractFlatJsonNumber(std::string_view json, std::string_view key) {
    const std::string needle = "\"" + std::string(key) + "\"";
    const std::size_t key_pos = json.find(needle);
    if (key_pos == std::string_view::npos) {
        return {};
    }
    const std::size_t colon = json.find(':', key_pos + needle.size());
    if (colon == std::string_view::npos) {
        return {};
    }
    std::size_t pos = json.find_first_not_of(" \t\r\n", colon + 1);
    if (pos == std::string_view::npos) {
        return {};
    }
    std::size_t end = pos;
    while (end < json.size()) {
        const char ch = json[end];
        if ((ch >= '0' && ch <= '9') || ch == '-' || ch == '+' || ch == '.' || ch == 'e' || ch == 'E') {
            ++end;
            continue;
        }
        break;
    }
    return std::string(json.substr(pos, end - pos));
}

std::vector<std::string_view> ExtractTopLevelObjectsFromArray(std::string_view json, std::string_view key) {
    std::vector<std::string_view> objects;
    const std::string needle = "\"" + std::string(key) + "\"";
    const std::size_t key_pos = json.find(needle);
    if (key_pos == std::string_view::npos) {
        return objects;
    }
    const std::size_t colon = json.find(':', key_pos + needle.size());
    if (colon == std::string_view::npos) {
        return objects;
    }
    std::size_t pos = json.find('[', colon + 1);
    if (pos == std::string_view::npos) {
        return objects;
    }
    ++pos;
    int depth = 0;
    bool in_string = false;
    bool escaped = false;
    std::size_t object_start = std::string_view::npos;
    for (; pos < json.size(); ++pos) {
        const char ch = json[pos];
        if (in_string) {
            if (escaped) {
                escaped = false;
            } else if (ch == '\\') {
                escaped = true;
            } else if (ch == '"') {
                in_string = false;
            }
            continue;
        }
        if (ch == '"') {
            in_string = true;
            continue;
        }
        if (ch == '{') {
            if (depth == 0) {
                object_start = pos;
            }
            ++depth;
            continue;
        }
        if (ch == '}') {
            --depth;
            if (depth == 0 && object_start != std::string_view::npos) {
                objects.push_back(json.substr(object_start, pos - object_start + 1));
                object_start = std::string_view::npos;
            }
            continue;
        }
        if (ch == ']' && depth == 0) {
            break;
        }
    }
    return objects;
}

UnitEditorView ParseUnitEditorSnapshot(std::string_view json) {
    UnitEditorView view;
    view.ok = ExtractJsonBool(json, "ok", false);
    view.available = ExtractJsonBool(json, "available", false);
    view.reason = ExtractFlatJsonString(json, "reason");
    view.selection_count = ExtractFlatJsonNumber(json, "selectionCount");
    view.unit_count = ExtractFlatJsonNumber(json, "unitCount");
    view.object_id = ExtractFlatJsonNumber(json, "objectId");
    for (std::string_view field_json : ExtractTopLevelObjectsFromArray(json, "fields")) {
        UnitFieldView field;
        field.id = static_cast<int>(ExtractJsonInt(field_json, "id", 0));
        field.name = ExtractFlatJsonString(field_json, "name");
        field.label = ExtractFlatJsonString(field_json, "label");
        field.value = ExtractFlatJsonNumber(field_json, "value");
        field.available = ExtractJsonBool(field_json, "available", false);
        field.editable = ExtractJsonBool(field_json, "editable", false);
        if (field.id != 0) {
            view.fields.push_back(std::move(field));
        }
    }
    if (view.reason.empty()) {
        view.reason = view.available ? "selected_unit" : "unavailable";
    }
    if (view.selection_count.empty()) {
        view.selection_count = "0";
    }
    if (view.unit_count.empty()) {
        view.unit_count = "0";
    }
    if (view.object_id.empty()) {
        view.object_id = "-";
    }
    return view;
}

const wchar_t* ResourceLabel(std::string_view name, bool chinese) {
    if (!chinese) {
        if (name == "food") {
            return L"Food";
        }
        if (name == "wood") {
            return L"Wood";
        }
        if (name == "stone") {
            return L"Stone";
        }
        if (name == "iron") {
            return L"Iron";
        }
        if (name == "soul") {
            return L"Soul";
        }
        if (name == "coin") {
            return L"Coin";
        }
        return L"-";
    }
    if (name == "food") {
        return L"\u98df\u7269";
    }
    if (name == "wood") {
        return L"\u6728\u6750";
    }
    if (name == "stone") {
        return L"\u77f3\u6599";
    }
    if (name == "iron") {
        return L"\u94c1";
    }
    if (name == "soul") {
        return L"\u7075\u9b42\u6c34\u6676";
    }
    if (name == "coin") {
        return L"\u91d1\u5e01";
    }
    return L"-";
}

std::wstring UnitFieldLabel(const UnitFieldView& field, bool chinese) {
    const std::string_view name = field.name;
    if (!chinese) {
        return AsciiToWide(field.label.empty() ? field.name : field.label);
    }
    if (name == "current_health") {
        return L"\u5f53\u524d\u751f\u547d";
    }
    if (name == "max_health") {
        return L"\u6700\u5927\u751f\u547d";
    }
    if (name == "damage") {
        return L"\u4f24\u5bb3";
    }
    if (name == "attack_rate") {
        return L"\u653b\u51fb\u9891\u7387";
    }
    if (name == "min_attack_range") {
        return L"\u6700\u5c0f\u5c04\u7a0b";
    }
    if (name == "max_attack_range") {
        return L"\u6700\u5927\u5c04\u7a0b";
    }
    if (name == "target_search_range") {
        return L"\u7d22\u654c\u8303\u56f4";
    }
    if (name == "move_speed") {
        return L"\u79fb\u52a8\u901f\u5ea6";
    }
    if (name == "rotation_speed") {
        return L"\u8f6c\u5411\u901f\u5ea6";
    }
    if (name == "acceleration") {
        return L"\u52a0\u901f\u5ea6";
    }
    if (name == "regeneration") {
        return L"\u751f\u547d\u6062\u590d";
    }
    if (name == "dodge") {
        return L"\u95ea\u907f";
    }
    if (name == "critical") {
        return L"\u66b4\u51fb";
    }
    if (name == "allowance_price") {
        return L"\u8865\u7ed9\u4ef7\u683c";
    }
    if (name == "spreader_price") {
        return L"\u6269\u6563\u4ef7\u683c";
    }
    return AsciiToWide(field.label.empty() ? field.name : field.label);
}

std::wstring UnitReasonLabel(std::string_view reason, bool chinese) {
    if (!chinese) {
        return AsciiToWide(reason);
    }
    if (reason == "selected_unit") {
        return L"\u5df2\u9009\u4e2d\u5355\u4f4d";
    }
    if (reason == "selected_unit_unavailable") {
        return L"\u672a\u9009\u4e2d\u53ef\u7f16\u8f91\u5355\u4f4d";
    }
    if (reason == "entity_manager_unavailable") {
        return L"ECS \u5b9e\u4f53\u7ba1\u7406\u5668\u4e0d\u53ef\u7528";
    }
    if (reason == "unavailable") {
        return L"\u4e0d\u53ef\u7528";
    }
    return AsciiToWide(reason);
}

std::wstring UnitEditorSummary(const UnitEditorView& view, bool chinese) {
    if (!chinese) {
        return L"selection=" + AsciiToWide(view.selection_count)
            + L" units=" + AsciiToWide(view.unit_count)
            + L" objectId=" + AsciiToWide(view.object_id)
            + L" state=" + AsciiToWide(view.reason);
    }
    return L"\u9009\u62e9 " + AsciiToWide(view.selection_count)
        + L"  \u5355\u4f4d " + AsciiToWide(view.unit_count)
        + L"  \u5bf9\u8c61ID " + AsciiToWide(view.object_id)
        + L"  \u72b6\u6001 " + UnitReasonLabel(view.reason, true);
}

const wchar_t* UnitEditorWindowTitle(bool chinese) {
    return chinese ? L"\u5916\u4ea4\u4e0d\u662f\u9009\u9879 - \u5175\u79cd\u7f16\u8f91" : L"Diplomacy Trainer - Unit Editor";
}

const wchar_t* SponsorUnlockWindowTitle(bool chinese) {
    return chinese ? L"\u5916\u4ea4\u4e0d\u662f\u9009\u9879 - \u8d5e\u52a9\u89e3\u9501" : L"Diplomacy Trainer - Sponsor Unlock";
}

RECT SponsorMachineCodeRect() {
    return RECT{28, 126, 514, 166};
}

RECT SponsorCopyButtonRect() {
    return RECT{530, 126, 672, 166};
}

RECT SponsorKeyInputRect() {
    return RECT{28, 224, 672, 266};
}

RECT SponsorActivateButtonRect() {
    return RECT{474, 300, 672, 342};
}

const wchar_t* ParameterLabel(std::string_view name, bool chinese) {
    if (!chinese) {
        if (name == "resource_gain_multiplier") {
            return L"Resource gain";
        }
        if (name == "research_speed_multiplier") {
            return L"Research speed";
        }
        if (name == "resource_capacity_multiplier") {
            return L"Capacity cap";
        }
        return L"-";
    }
    if (name == "resource_gain_multiplier") {
        return L"\u8d44\u6e90\u83b7\u53d6";
    }
    if (name == "research_speed_multiplier") {
        return L"\u7814\u7a76\u901f\u5ea6";
    }
    if (name == "resource_capacity_multiplier") {
        return L"\u5bb9\u91cf\u4e0a\u9650";
    }
    return L"-";
}

const wchar_t* ExpansionInterfaceLabel(std::string_view name, bool chinese) {
    if (!chinese) {
        if (name == "resource_gain_multiplier") {
            return L"Resource gain";
        }
        if (name == "research_speed_multiplier") {
            return L"Research speed";
        }
        if (name == "resource_capacity_multiplier") {
            return L"Capacity";
        }
        if (name == "instant_build") {
            return L"Instant build";
        }
        if (name == "instant_train") {
            return L"Instant train";
        }
        if (name == "free_build_train") {
            return L"Free build/train";
        }
        return L"-";
    }
    if (name == "resource_gain_multiplier") {
        return L"\u8d44\u6e90\u83b7\u53d6";
    }
    if (name == "research_speed_multiplier") {
        return L"\u7814\u7a76\u901f\u5ea6";
    }
    if (name == "resource_capacity_multiplier") {
        return L"\u5bb9\u91cf\u4e0a\u9650";
    }
    if (name == "instant_build") {
        return L"\u77ac\u95f4\u5efa\u7b51";
    }
    if (name == "instant_train") {
        return L"\u77ac\u95f4\u8bad\u7ec3";
    }
    if (name == "free_build_train") {
        return L"\u514d\u8d39\u5efa\u7b51/\u8bad\u7ec3";
    }
    return L"-";
}

const wchar_t* LevelLabel(std::string_view level, bool chinese) {
    if (!chinese) {
        if (level == "warn") {
            return L"WARN";
        }
        if (level == "error") {
            return L"ERROR";
        }
        return L"INFO";
    }
    if (level == "warn") {
        return L"\u8b66\u544a";
    }
    if (level == "error") {
        return L"\u9519\u8bef";
    }
    return L"\u4fe1\u606f";
}

RECT ContentViewportRect() {
    return RECT{24, kContentTop, 876, kContentBottom};
}

RECT ScrollTrackRect() {
    return RECT{864, kContentTop + 8, 872, kContentBottom - 8};
}

RECT ResizeGripRect() {
    return RECT{872, 652, 892, 672};
}

RECT OverlayDragRect() {
    return RECT{8, 8, kOverlayWidth - 8, 84};
}

int ResourceSectionHeight(bool collapsed) {
    return collapsed ? 52 : 362;
}

int ParameterSectionHeight(bool collapsed) {
    return collapsed ? 52 : 244;
}

int ExperimentalSectionHeight(bool collapsed) {
    if (collapsed) {
        return 52;
    }
    const int rows = std::max(1, static_cast<int>((ExpansionInterfaceOrder().size() + 1) / 2));
    return 172 + rows * 42;
}

RECT ResourceSectionRect(bool collapsed) {
    return RECT{24, kContentTop, 860, kContentTop + ResourceSectionHeight(collapsed)};
}

RECT ParameterSectionRect(bool resources_collapsed, bool parameters_collapsed) {
    const RECT resources = ResourceSectionRect(resources_collapsed);
    const int top = resources.bottom + kSectionGap;
    return RECT{24, top, 860, top + ParameterSectionHeight(parameters_collapsed)};
}

RECT ExperimentalSectionRect(bool resources_collapsed, bool parameters_collapsed, bool experimental_collapsed) {
    const RECT parameters = ParameterSectionRect(resources_collapsed, parameters_collapsed);
    const int top = parameters.bottom + kSectionGap;
    return RECT{24, top, 860, top + ExperimentalSectionHeight(experimental_collapsed)};
}

RECT LogSectionRect(bool resources_collapsed, bool parameters_collapsed, bool experimental_collapsed) {
    const RECT experimental = ExperimentalSectionRect(resources_collapsed, parameters_collapsed, experimental_collapsed);
    const int top = experimental.bottom + kSectionGap;
    return RECT{24, top, 860, top + 178};
}

int OverlayContentHeight(bool resources_collapsed, bool parameters_collapsed, bool experimental_collapsed) {
    const RECT log = LogSectionRect(resources_collapsed, parameters_collapsed, experimental_collapsed);
    return log.bottom - kContentTop + 14;
}

RECT SectionToggleRect(const RECT& section) {
    return RECT{section.right - 80, section.top + 10, section.right - 16, section.top + 34};
}

RECT ResourceBatchApplyRect(const RECT& section) {
    return RECT{section.right - 218, section.top + 10, section.right - 92, section.top + 34};
}

RECT ScrolledRect(RECT rect, int scroll_offset) {
    rect.top -= scroll_offset;
    rect.bottom -= scroll_offset;
    return rect;
}

bool Intersects(const RECT& a, const RECT& b) {
    return a.left < b.right && a.right > b.left && a.top < b.bottom && a.bottom > b.top;
}

RECT ResourceRowRect(int section_top, int index) {
    const int top = section_top + 58 + index * 48;
    return RECT{44, top, 834, top + 38};
}

RECT ResourceInputRect(int section_top, int index) {
    const RECT row = ResourceRowRect(section_top, index);
    return RECT{row.right - 278, row.top + 7, row.right - 154, row.bottom - 7};
}

RECT ResourceApplyRect(int section_top, int index) {
    const RECT row = ResourceRowRect(section_top, index);
    return RECT{row.right - 138, row.top + 7, row.right - 10, row.bottom - 7};
}

RECT ParameterRowRect(int section_top, int index) {
    const int top = section_top + 58 + index * 60;
    return RECT{44, top, 834, top + 54};
}

RECT ParameterSliderRect(int section_top, int index) {
    const RECT row = ParameterRowRect(section_top, index);
    return RECT{row.left + 280, row.top + 26, row.left + 562, row.top + 38};
}

RECT ParameterInputRect(int section_top, int index) {
    const RECT row = ParameterRowRect(section_top, index);
    return RECT{row.right - 214, row.top + 13, row.right - 144, row.bottom - 13};
}

RECT ParameterApplyRect(int section_top, int index) {
    const RECT row = ParameterRowRect(section_top, index);
    return RECT{row.right - 128, row.top + 13, row.right - 10, row.bottom - 13};
}

RECT ResearchToggleRect(int section_top) {
    return RECT{44, section_top + 58, 834, section_top + 94};
}

RECT ExpansionSlotRect(int section_top, int index) {
    const int column = index % 2;
    const int row = index / 2;
    const int left = 44 + column * 398;
    const int top = section_top + 154 + row * 42;
    return RECT{left, top, left + 386, top + 34};
}

RECT LanguageToggleRect() {
    return RECT{800, 24, 876, 64};
}

RECT UnitEditorButtonRect() {
    return RECT{594, 626, 734, 660};
}

RECT ExitButtonRect() {
    return RECT{744, 626, 876, 660};
}

int UnitEditorScalePercent(int width, int height) {
    const int width_scale = MulDiv(std::max(1, width), 100, kUnitEditorWidth);
    const int height_scale = MulDiv(std::max(1, height), 100, kUnitEditorHeight);
    return std::clamp(std::min(width_scale, height_scale), 88, 145);
}

int ScaleUnitEditorMetric(int value, int width, int height) {
    return std::max(1, MulDiv(value, UnitEditorScalePercent(width, height), 100));
}

int UnitEditorRowsTop(int width, int height) {
    return ScaleUnitEditorMetric(kUnitEditorRowsTop, width, height);
}

int UnitEditorFooterHeight(int width, int height) {
    return ScaleUnitEditorMetric(kUnitEditorFooterHeight, width, height);
}

int UnitEditorRowHeight(int width, int height) {
    return ScaleUnitEditorMetric(kUnitEditorRowHeight, width, height);
}

RECT UnitEditorRowsViewportRect(int width, int height) {
    const int margin = ScaleUnitEditorMetric(20, width, height);
    const int top = UnitEditorRowsTop(width, height);
    const int footer = UnitEditorFooterHeight(width, height);
    return RECT{
        margin,
        top,
        std::max(margin + 32, width - margin),
        std::max(top + UnitEditorRowHeight(width, height), height - footer)};
}

int UnitEditorRowsContentHeight(int field_count, int width, int height) {
    return std::max(0, field_count * UnitEditorRowHeight(width, height));
}

int ClampUnitEditorScrollOffset(int scroll_offset, int field_count, int width, int height) {
    const RECT viewport = UnitEditorRowsViewportRect(width, height);
    const int viewport_height = std::max(1, static_cast<int>(viewport.bottom - viewport.top));
    const int max_scroll = std::max(0, UnitEditorRowsContentHeight(field_count, width, height) - viewport_height);
    return std::clamp(scroll_offset, 0, max_scroll);
}

RECT UnitFieldRowRect(int width, int height, int index, int scroll_offset) {
    const int margin = ScaleUnitEditorMetric(24, width, height);
    const int row_height = UnitEditorRowHeight(width, height);
    const int top = UnitEditorRowsTop(width, height) + index * row_height - scroll_offset;
    return RECT{margin, top, std::max(margin + 220, width - margin - ScaleUnitEditorMetric(10, width, height)), top + row_height - ScaleUnitEditorMetric(8, width, height)};
}

RECT UnitFieldInputRect(int width, int height, int index, int scroll_offset) {
    const RECT row = UnitFieldRowRect(width, height, index, scroll_offset);
    const int inset = ScaleUnitEditorMetric(8, width, height);
    const int apply_width = ScaleUnitEditorMetric(82, width, height);
    const int input_width = ScaleUnitEditorMetric(150, width, height);
    const int gap = ScaleUnitEditorMetric(12, width, height);
    const int apply_left = row.right - inset - apply_width;
    return RECT{apply_left - gap - input_width, row.top + inset, apply_left - gap, row.bottom - inset};
}

RECT UnitFieldApplyRect(int width, int height, int index, int scroll_offset) {
    const RECT row = UnitFieldRowRect(width, height, index, scroll_offset);
    const int inset = ScaleUnitEditorMetric(8, width, height);
    const int apply_width = ScaleUnitEditorMetric(82, width, height);
    return RECT{row.right - inset - apply_width, row.top + inset, row.right - inset, row.bottom - inset};
}

int ClampScrollOffset(int scroll_offset, int content_height) {
    const RECT viewport = ContentViewportRect();
    const int viewport_height = viewport.bottom - viewport.top;
    const int max_scroll = std::max(0, content_height - viewport_height);
    return std::clamp(scroll_offset, 0, max_scroll);
}

int ClampScalePercent(int scale_percent) {
    return std::clamp(scale_percent, kMinOverlayScalePercent, kMaxOverlayScalePercent);
}

int ScaleDimension(int value, int scale_percent) {
    return std::max(1, MulDiv(value, ClampScalePercent(scale_percent), 100));
}

POINT ClientToDesignPoint(HWND hwnd, int x, int y) {
    RECT client{};
    GetClientRect(hwnd, &client);
    const int width = std::max(1, static_cast<int>(client.right - client.left));
    const int height = std::max(1, static_cast<int>(client.bottom - client.top));
    return POINT{
        MulDiv(x, kOverlayWidth, width),
        MulDiv(y, kOverlayHeight, height),
    };
}

bool ContainsPoint(const RECT& rect, int x, int y) {
    return x >= rect.left && x < rect.right && y >= rect.top && y < rect.bottom;
}

LRESULT OverlayHitTest(HWND hwnd, LPARAM lparam) {
    POINT client{GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)};
    ScreenToClient(hwnd, &client);
    const POINT design = ClientToDesignPoint(hwnd, client.x, client.y);
    if (ContainsPoint(OverlayDragRect(), design.x, design.y)
        && !ContainsPoint(LanguageToggleRect(), design.x, design.y)) {
        return HTCAPTION;
    }
    return HTCLIENT;
}

std::optional<int> FindResourceIndexAtInput(int x, int y, int section_top, bool collapsed) {
    if (collapsed) {
        return std::nullopt;
    }
    const auto resources = ResourceOrder();
    for (int index = 0; index < static_cast<int>(resources.size()); ++index) {
        if (ContainsPoint(ResourceInputRect(section_top, index), x, y)) {
            return index;
        }
    }
    return std::nullopt;
}

std::optional<int> FindResourceIndexAtApply(int x, int y, int section_top, bool collapsed) {
    if (collapsed) {
        return std::nullopt;
    }
    const auto resources = ResourceOrder();
    for (int index = 0; index < static_cast<int>(resources.size()); ++index) {
        if (ContainsPoint(ResourceApplyRect(section_top, index), x, y)) {
            return index;
        }
    }
    return std::nullopt;
}

std::optional<int> FindParameterIndexAtInput(int x, int y, int section_top, bool collapsed) {
    if (collapsed) {
        return std::nullopt;
    }
    const auto parameters = ParameterOrder();
    for (int index = 0; index < static_cast<int>(parameters.size()); ++index) {
        if (ContainsPoint(ParameterInputRect(section_top, index), x, y)) {
            return index;
        }
    }
    return std::nullopt;
}

std::optional<int> FindParameterIndexAtApply(int x, int y, int section_top, bool collapsed) {
    if (collapsed) {
        return std::nullopt;
    }
    const auto parameters = ParameterOrder();
    for (int index = 0; index < static_cast<int>(parameters.size()); ++index) {
        if (ContainsPoint(ParameterApplyRect(section_top, index), x, y)) {
            return index;
        }
    }
    return std::nullopt;
}

std::optional<int> FindParameterIndexAtSlider(int x, int y, int section_top, bool collapsed) {
    if (collapsed) {
        return std::nullopt;
    }
    const auto parameters = ParameterOrder();
    for (int index = 0; index < static_cast<int>(parameters.size()); ++index) {
        if (ContainsPoint(ParameterSliderRect(section_top, index), x, y)) {
            return index;
        }
    }
    return std::nullopt;
}

std::optional<int> FindExpansionIndexAtSlot(int x, int y, int section_top, bool collapsed) {
    if (collapsed) {
        return std::nullopt;
    }
    const auto interfaces = ExpansionInterfaceOrder();
    for (int index = 0; index < static_cast<int>(interfaces.size()); ++index) {
        if (ContainsPoint(ExpansionSlotRect(section_top, index), x, y)) {
            return index;
        }
    }
    return std::nullopt;
}

int ParseIntegerOrZero(const std::string& text) {
    if (text.empty() || text == "-") {
        return 0;
    }
    return std::stoi(text);
}

double ParseDoubleOrOne(const std::string& text) {
    if (text.empty() || text == "-") {
        return 1.0;
    }
    return std::stod(text);
}

std::string FormatParameterValue(double value) {
    std::ostringstream out;
    out.precision(4);
    out << value;
    return out.str();
}

double SliderValueFromPoint(const RECT& slider, int x) {
    constexpr double min_value = 1.0;
    constexpr double max_value = 10.0;
    const int width = std::max(1, static_cast<int>(slider.right - slider.left));
    const double ratio = std::clamp(static_cast<double>(x - slider.left) / static_cast<double>(width), 0.0, 1.0);
    return std::round(min_value + ratio * (max_value - min_value));
}

HFONT MakeFont(const wchar_t* face, int height, int weight) {
    return CreateFontW(
        height,
        0,
        0,
        0,
        weight,
        FALSE,
        FALSE,
        FALSE,
        DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY,
        DEFAULT_PITCH | FF_DONTCARE,
        face);
}

void FillRectColor(HDC dc, const RECT& rect, COLORREF color) {
    HBRUSH brush = CreateSolidBrush(color);
    FillRect(dc, &rect, brush);
    DeleteObject(brush);
}

void DrawRoundPanel(HDC dc, const RECT& rect, COLORREF fill, COLORREF border) {
    HBRUSH brush = CreateSolidBrush(fill);
    HPEN pen = CreatePen(PS_SOLID, 1, border);
    HGDIOBJ old_brush = SelectObject(dc, brush);
    HGDIOBJ old_pen = SelectObject(dc, pen);
    RoundRect(dc, rect.left, rect.top, rect.right, rect.bottom, kCornerRadius, kCornerRadius);
    SelectObject(dc, old_pen);
    SelectObject(dc, old_brush);
    DeleteObject(pen);
    DeleteObject(brush);
}

void DrawTextBox(HDC dc, const std::string& text, RECT rect, COLORREF color, HFONT font, UINT format) {
    HGDIOBJ old_font = SelectObject(dc, font);
    SetTextColor(dc, color);
    DrawTextA(dc, text.c_str(), static_cast<int>(text.size()), &rect, format | DT_NOPREFIX);
    SelectObject(dc, old_font);
}

void DrawTextBox(HDC dc, std::wstring_view text, RECT rect, COLORREF color, HFONT font, UINT format) {
    HGDIOBJ old_font = SelectObject(dc, font);
    SetTextColor(dc, color);
    DrawTextW(dc, text.data(), static_cast<int>(text.size()), &rect, format | DT_NOPREFIX);
    SelectObject(dc, old_font);
}

void DrawSectionTitle(HDC dc, std::wstring_view title, RECT rect, HFONT font) {
    RECT accent{rect.left + 12, rect.top + 13, rect.left + 16, rect.top + 31};
    FillRectColor(dc, accent, RGB(86, 210, 220));
    RECT text{rect.left + 24, rect.top + 8, rect.right - 12, rect.top + 34};
    DrawTextBox(dc, title, text, RGB(231, 246, 242), font, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
}

void DrawSectionTitle(HDC dc, const char* title, RECT rect, HFONT font) {
    DrawSectionTitle(dc, AsciiToWide(title), rect, font);
}

void DrawChip(HDC dc, const RECT& rect, std::wstring_view label, std::wstring_view value, COLORREF accent, HFONT label_font, HFONT value_font) {
    DrawRoundPanel(dc, rect, RGB(24, 31, 34), RGB(58, 74, 78));
    RECT line{rect.left, rect.top, rect.left + 4, rect.bottom};
    FillRectColor(dc, line, accent);
    RECT label_rect{rect.left + 12, rect.top + 5, rect.right - 10, rect.top + 20};
    DrawTextBox(dc, label, label_rect, RGB(139, 158, 163), label_font, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    RECT value_rect{rect.left + 12, rect.top + 18, rect.right - 10, rect.bottom - 4};
    DrawTextBox(dc, value, value_rect, RGB(235, 248, 244), value_font, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
}

void DrawChip(HDC dc, const RECT& rect, const std::string& label, const std::string& value, COLORREF accent, HFONT label_font, HFONT value_font) {
    DrawChip(dc, rect, AsciiToWide(label), AsciiToWide(value), accent, label_font, value_font);
}

void DrawPill(HDC dc, const RECT& rect, std::wstring_view text, COLORREF fill, COLORREF border, COLORREF color, HFONT font) {
    DrawRoundPanel(dc, rect, fill, border);
    DrawTextBox(dc, text, rect, color, font, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
}

void DrawKeyValue(HDC dc, int x, int y, int width, const std::string& key, const std::string& value, HFONT label_font, HFONT value_font) {
    RECT key_rect{x, y, x + 88, y + 22};
    DrawTextBox(dc, key, key_rect, RGB(138, 155, 160), label_font, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    RECT value_rect{x + 92, y, x + width, y + 22};
    DrawTextBox(dc, value, value_rect, RGB(225, 239, 235), value_font, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
}

void DrawStateDot(HDC dc, const RECT& rect, bool active) {
    const COLORREF fill = active ? RGB(106, 235, 151) : RGB(83, 93, 96);
    const COLORREF border = active ? RGB(173, 255, 199) : RGB(118, 130, 132);
    DrawRoundPanel(dc, rect, fill, border);
}

void DrawStateList(HDC dc, const std::vector<NamedState>& states, const RECT& rect, HFONT label_font, HFONT value_font) {
    const int columns = 1;
    const int row_height = 22;
    const int column_width = (rect.right - rect.left) / columns;
    const int max_rows = std::max(1, static_cast<int>((rect.bottom - rect.top) / row_height));
    const int max_items = std::min<int>(static_cast<int>(states.size()), max_rows * columns);
    for (int index = 0; index < max_items; ++index) {
        const int column = index / max_rows;
        const int row = index % max_rows;
        const int x = rect.left + column * column_width;
        const int y = rect.top + row * row_height;
        RECT dot{x, y + 5, x + 17, y + 17};
        DrawStateDot(dc, dot, states[index].active);

        RECT name_rect{x + 24, y, x + column_width - 48, y + 22};
        DrawTextBox(dc, states[index].name, name_rect, RGB(226, 241, 237), label_font, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

        RECT state_rect{x + column_width - 46, y, x + column_width - 8, y + 22};
        DrawTextBox(dc, states[index].active ? "on" : "off", state_rect, states[index].active ? RGB(126, 240, 160) : RGB(126, 138, 140), value_font, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    }
}

std::wstring CompactLogMessage(const LogEntry& entry) {
    if (StartsWith(entry.message, "feature_param_set_inactive:")) {
        return L"param inactive: " + AsciiToWide(entry.message.substr(27));
    }
    if (StartsWith(entry.message, "feature_param_set_rejected:")) {
        return L"param rejected: " + AsciiToWide(entry.message.substr(27));
    }
    if (StartsWith(entry.message, "auto_hook_enabled:")) {
        return L"auto hook: " + AsciiToWide(entry.message.substr(18));
    }
    return AsciiToWide(entry.message);
}

COLORREF LogColor(const LogEntry& entry) {
    if (entry.level == "error") {
        return RGB(255, 156, 142);
    }
    if (entry.level == "warn") {
        return RGB(238, 204, 128);
    }
    return RGB(178, 199, 202);
}

void DrawLogPanel(HDC dc, Logger& logger, const RECT& rect, HFONT section_font, HFONT log_font, HFONT small_font, bool chinese) {
    DrawRoundPanel(dc, rect, RGB(22, 28, 31), RGB(48, 62, 66));
    const UiText& text = Text(chinese);
    DrawSectionTitle(dc, text.log_title, rect, section_font);

    const auto entries = logger.Tail(0);
    RECT line_rect{rect.left + 16, rect.top + 42, rect.right - 12, rect.top + 62};
    const int line_height = 20;
    const int max_lines = std::max(1, static_cast<int>((rect.bottom - line_rect.top - 12) / line_height));
    if (entries.empty()) {
        DrawTextBox(dc, text.no_logs, line_rect, RGB(132, 158, 163), small_font, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        return;
    }

    const std::size_t start = entries.size() > static_cast<std::size_t>(max_lines)
        ? entries.size() - static_cast<std::size_t>(max_lines)
        : 0;
    for (std::size_t index = start; index < entries.size(); ++index) {
        const auto& entry = entries[index];
        std::wstring line = L"#" + AsciiToWide(std::to_string(entry.sequence)) + L" ";
        line += LevelLabel(entry.level, chinese);
        line += L" ";
        line += CompactLogMessage(entry);
        DrawTextBox(dc, line, line_rect, LogColor(entry), log_font, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        line_rect.top += line_height;
        line_rect.bottom += line_height;
    }
}

void DrawExpansionSlot(HDC dc, const RECT& rect, std::wstring_view label, std::wstring_view gate, HFONT small_font, HFONT label_font, bool managed, bool active) {
    DrawRoundPanel(
        dc,
        rect,
        active ? RGB(30, 63, 48) : RGB(17, 22, 24),
        managed ? (active ? RGB(106, 235, 151) : RGB(82, 111, 103)) : RGB(72, 63, 45));
    RECT label_rect{rect.left + 8, rect.top + 3, rect.right - 8, rect.top + 19};
    DrawTextBox(dc, label, label_rect, RGB(229, 238, 235), label_font, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    RECT gate_rect{rect.left + 8, rect.top + 18, rect.right - 8, rect.bottom - 2};
    DrawTextBox(dc, gate, gate_rect, managed ? (active ? RGB(166, 255, 194) : RGB(132, 188, 176)) : RGB(222, 192, 108), small_font, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
}

void DrawSectionTitleWithToggle(HDC dc, std::wstring_view title, const RECT& section, bool collapsed, const UiText& text, HFONT section_font, HFONT small_font) {
    DrawSectionTitle(dc, title, section, section_font);
    const RECT toggle = SectionToggleRect(section);
    DrawPill(dc,
        toggle,
        collapsed ? text.show_details : text.hide_details,
        collapsed ? RGB(24, 31, 34) : RGB(30, 52, 48),
        collapsed ? RGB(76, 86, 88) : RGB(106, 235, 151),
        collapsed ? RGB(178, 199, 202) : RGB(210, 255, 224),
        small_font);
}

void DrawScrollbar(HDC dc, int content_height, int scroll_offset) {
    const RECT viewport = ContentViewportRect();
    const RECT track = ScrollTrackRect();
    const int viewport_height = viewport.bottom - viewport.top;
    if (content_height <= viewport_height) {
        return;
    }

    DrawRoundPanel(dc, track, RGB(13, 18, 20), RGB(48, 62, 66));
    const int track_height = std::max(1, static_cast<int>(track.bottom - track.top));
    const int thumb_height = std::clamp(MulDiv(viewport_height, track_height, content_height), 38, track_height);
    const int max_scroll = std::max(1, content_height - viewport_height);
    const int available = std::max(0, track_height - thumb_height);
    const int thumb_top = track.top + MulDiv(std::clamp(scroll_offset, 0, max_scroll), available, max_scroll);
    RECT thumb{track.left + 1, thumb_top, track.right - 1, thumb_top + thumb_height};
    DrawRoundPanel(dc, thumb, RGB(88, 218, 225), RGB(138, 238, 244));
}

void DrawUnitEditorScrollbar(HDC dc, int width, int height, int field_count, int scroll_offset) {
    const RECT viewport = UnitEditorRowsViewportRect(width, height);
    const int content_height = UnitEditorRowsContentHeight(field_count, width, height);
    const int viewport_height = std::max(1, static_cast<int>(viewport.bottom - viewport.top));
    if (content_height <= viewport_height) {
        return;
    }

    const int track_width = ScaleUnitEditorMetric(8, width, height);
    const int track_right = width - ScaleUnitEditorMetric(10, width, height);
    const RECT track{std::max(0, track_right - track_width), viewport.top + 2, std::max(0, track_right), viewport.bottom - 2};
    DrawRoundPanel(dc, track, RGB(13, 18, 20), RGB(48, 62, 66));
    const int track_height = std::max(1, static_cast<int>(track.bottom - track.top));
    const int thumb_height = std::clamp(MulDiv(viewport_height, track_height, content_height), ScaleUnitEditorMetric(36, width, height), track_height);
    const int max_scroll = std::max(1, content_height - viewport_height);
    const int available = std::max(0, track_height - thumb_height);
    const int thumb_top = track.top + MulDiv(std::clamp(scroll_offset, 0, max_scroll), available, max_scroll);
    RECT thumb{track.left + 1, thumb_top, track.right - 1, thumb_top + thumb_height};
    DrawRoundPanel(dc, thumb, RGB(88, 218, 225), RGB(138, 238, 244));
}

void DrawResizeGrip(HDC dc, const RECT& rect) {
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(122, 148, 152));
    HGDIOBJ old_pen = SelectObject(dc, pen);
    for (int offset = 0; offset < 12; offset += 5) {
        MoveToEx(dc, rect.right - 3 - offset, rect.bottom - 1, nullptr);
        LineTo(dc, rect.right - 1, rect.bottom - 3 - offset);
    }
    SelectObject(dc, old_pen);
    DeleteObject(pen);
}

}  // namespace

OverlayController::OverlayController(Logger& logger, OverlayActionHandler action_handler)
    : logger_(logger), action_handler_(std::move(action_handler)) {}

OverlayController::~OverlayController() {
    Stop();
}

bool OverlayController::Start(HMODULE module) {
    if (running_.load() || worker_.joinable()) {
        return true;
    }
    stop_requested_.store(false);
    worker_ = std::thread([this, module] { ThreadMain(module); });
    for (int attempt = 0; attempt < 40; ++attempt) {
        if (running_.load()) {
            return true;
        }
        Sleep(25);
    }
    logger_.Warn("overlay_start_pending");
    return true;
}

void OverlayController::Stop() {
    stop_requested_.store(true);
    const DWORD id = thread_id_.load();
    if (window_ != nullptr) {
        PostMessageW(window_, WM_CLOSE, 0, 0);
    } else if (id != 0) {
        PostThreadMessageW(id, WM_QUIT, 0, 0);
    }
    if (worker_.joinable() && worker_.get_id() != std::this_thread::get_id()) {
        worker_.join();
    }
    running_.store(false);
    visible_.store(false);
    actual_visible_.store(false);
    thread_id_.store(0);
}

void OverlayController::Show() {
    visible_.store(true);
    if (window_ != nullptr) {
        PostMessageW(window_, kShowMessage, 0, 0);
    }
}

void OverlayController::Hide() {
    visible_.store(false);
    if (window_ != nullptr) {
        PostMessageW(window_, kHideMessage, 0, 0);
    }
}

void OverlayController::Toggle() {
    visible_.store(!visible_.load());
    if (window_ != nullptr) {
        PostMessageW(window_, kToggleMessage, 0, 0);
    }
}

void OverlayController::UpdateSnapshot(std::string text) {
    {
        std::lock_guard lock(mutex_);
        snapshot_ = std::move(text);
    }
    if (window_ != nullptr) {
        InvalidateRect(window_, nullptr, TRUE);
    }
}

void OverlayController::ConfigureHotkeys(std::vector<OverlayHotkeyBinding> bindings) {
    std::string summary = "none";
    for (const auto& binding : bindings) {
        if (binding.action_id == "overlay.toggle" && !binding.binding.empty()) {
            summary = binding.binding;
            break;
        }
    }
    {
        std::lock_guard lock(mutex_);
        configured_hotkeys_ = std::move(bindings);
        hotkey_summary_ = std::move(summary);
    }
    if (window_ != nullptr) {
        PostMessageW(window_, kHotkeysChangedMessage, 0, 0);
        InvalidateRect(window_, nullptr, FALSE);
    }
}

void OverlayController::ToggleSection(std::string_view section) {
    WPARAM code = 0;
    if (section == "resources") {
        code = 1;
    } else if (section == "parameters") {
        code = 2;
    } else if (section == "experimental") {
        code = 3;
    }
    if (code != 0 && window_ != nullptr) {
        PostMessageW(window_, kToggleSectionMessage, code, 0);
    }
}

bool OverlayController::IsRunning() const {
    return running_.load();
}

bool OverlayController::IsVisible() const {
    return actual_visible_.load();
}

std::string OverlayController::StatusJson() const {
    return "{\"running\":"
        + std::string(running_.load() ? "true" : "false")
        + ",\"visible\":"
        + std::string(actual_visible_.load() ? "true" : "false")
        + ",\"hotkey\":" + JsonString(HotkeySummary())
        + ",\"mode\":\"interactive\",\"language\":\""
        + std::string(language_chinese_.load() ? "zh-CN" : "en-US")
        + "\",\"snapshot\":"
        + JsonString(SnapshotText())
        + "}";
}

LRESULT CALLBACK OverlayController::WindowProc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) {
    auto* self = reinterpret_cast<OverlayController*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (message == WM_NCCREATE) {
        const auto* create = reinterpret_cast<CREATESTRUCTW*>(lparam);
        self = static_cast<OverlayController*>(create->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    }
    if (self == nullptr) {
        return DefWindowProcW(hwnd, message, wparam, lparam);
    }

    if (hwnd == self->unit_editor_window_) {
        switch (message) {
            case WM_GETMINMAXINFO: {
                auto* info = reinterpret_cast<MINMAXINFO*>(lparam);
                info->ptMinTrackSize.x = kUnitEditorMinWidth;
                info->ptMinTrackSize.y = kUnitEditorMinHeight;
                return 0;
            }
            case kUnitEditorRefreshMessage:
                self->RefreshUnitEditorState();
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            case WM_TIMER:
                self->RefreshUnitEditorState();
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            case WM_LBUTTONDOWN:
                self->HandleUnitEditorMouseDown(GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam));
                return 0;
            case WM_MOUSEWHEEL:
                self->HandleUnitEditorMouseWheel(GET_WHEEL_DELTA_WPARAM(wparam));
                return 0;
            case WM_KEYDOWN:
                self->HandleUnitEditorKeyDown(wparam);
                return 0;
            case WM_CHAR:
                self->HandleUnitEditorChar(wparam);
                return 0;
            case WM_SIZE:
                if (wparam != SIZE_MINIMIZED) {
                    const UnitEditorView view = ParseUnitEditorSnapshot(self->unit_editor_snapshot_);
                    const int width = std::max(1, static_cast<int>(LOWORD(lparam)));
                    const int height = std::max(1, static_cast<int>(HIWORD(lparam)));
                    self->unit_editor_scroll_offset_ = ClampUnitEditorScrollOffset(
                        self->unit_editor_scroll_offset_,
                        static_cast<int>(view.fields.size()),
                        width,
                        height);
                }
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            case WM_PAINT:
                self->PaintUnitEditor(hwnd);
                return 0;
            case WM_ERASEBKGND:
                return 1;
            case WM_CLOSE:
                self->CloseUnitEditorOnThread();
                return 0;
            default:
                return DefWindowProcW(hwnd, message, wparam, lparam);
        }
    }

    if (hwnd == self->sponsor_unlock_window_) {
        switch (message) {
            case WM_LBUTTONDOWN:
                self->HandleSponsorUnlockMouseDown(GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam));
                return 0;
            case WM_CHAR:
                self->HandleSponsorUnlockChar(wparam);
                return 0;
            case WM_KEYDOWN:
                if (wparam == VK_ESCAPE) {
                    self->CloseSponsorUnlockOnThread();
                    return 0;
                }
                break;
            case WM_PAINT:
                self->PaintSponsorUnlock(hwnd);
                return 0;
            case WM_ERASEBKGND:
                return 1;
            case WM_CLOSE:
                self->CloseSponsorUnlockOnThread();
                return 0;
            default:
                return DefWindowProcW(hwnd, message, wparam, lparam);
        }
    }

    switch (message) {
        case WM_NCHITTEST:
            return OverlayHitTest(hwnd, lparam);
        case kShowMessage:
            self->SetVisibleOnThread(true);
            return 0;
        case kHideMessage:
            self->SetVisibleOnThread(false);
            return 0;
        case kToggleMessage:
            self->SetVisibleOnThread(!IsWindowVisible(hwnd));
            return 0;
        case kHotkeysChangedMessage:
            self->ApplyHotkeysOnThread();
            return 0;
        case kToggleSectionMessage:
            if (wparam == 1) {
                self->ToggleSectionOnThread("resources");
            } else if (wparam == 2) {
                self->ToggleSectionOnThread("parameters");
            } else if (wparam == 3) {
                self->ToggleSectionOnThread("experimental");
            }
            return 0;
        case kRefreshMessage:
            if (self->action_handler_) {
                (void)self->action_handler_(OverlayActionRequest{"refresh", {}, 0, false});
            }
            return 0;
        case WM_HOTKEY:
            if (const auto found = self->registered_hotkey_actions_.find(static_cast<int>(wparam));
                found != self->registered_hotkey_actions_.end()) {
                if (self->action_handler_) {
                    (void)self->action_handler_(OverlayActionRequest{"hotkey.trigger", found->second, 0, false});
                }
                return 0;
            }
            break;
        case WM_TIMER:
            self->SyncOwnerVisibility();
            if (IsWindowVisible(hwnd)) {
                PostMessageW(hwnd, kRefreshMessage, 0, 0);
            }
            return 0;
        case WM_LBUTTONDOWN:
            self->HandleMouseDown(GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam));
            return 0;
        case WM_MOUSEMOVE:
            self->HandleMouseMove(GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam));
            return 0;
        case WM_LBUTTONUP:
            self->HandleMouseUp();
            return 0;
        case WM_SIZE:
            if (wparam != SIZE_MINIMIZED) {
                const int width = std::max(1, static_cast<int>(LOWORD(lparam)));
                const int height = std::max(1, static_cast<int>(HIWORD(lparam)));
                const int scale_percent = std::max(MulDiv(width, 100, kOverlayWidth), MulDiv(height, 100, kOverlayHeight));
                self->overlay_scale_percent_.store(ClampScalePercent(scale_percent));
                self->overlay_scroll_offset_.store(ClampScrollOffset(
                    self->overlay_scroll_offset_.load(),
                    OverlayContentHeight(self->resources_collapsed_, self->parameters_collapsed_, self->experimental_collapsed_)));
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        case WM_MOUSEWHEEL:
            self->HandleMouseWheel(GET_WHEEL_DELTA_WPARAM(wparam));
            return 0;
        case WM_KEYDOWN:
            self->HandleKeyDown(wparam);
            return 0;
        case WM_CHAR:
            self->HandleChar(wparam);
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT:
            self->Paint(hwnd);
            return 0;
        case WM_CLOSE:
            DestroyWindow(hwnd);
            return 0;
        case WM_DESTROY:
            self->window_ = nullptr;
            PostQuitMessage(0);
            return 0;
        default:
            return DefWindowProcW(hwnd, message, wparam, lparam);
    }
    return DefWindowProcW(hwnd, message, wparam, lparam);
}

void OverlayController::ThreadMain(HMODULE module) {
    thread_id_.store(GetCurrentThreadId());
    if (!CreateOverlayWindow(module)) {
        logger_.Warn("overlay_window_create_failed");
        running_.store(true);
        MSG msg{};
        while (!stop_requested_.load() && GetMessageW(&msg, nullptr, 0, 0) > 0) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        running_.store(false);
        return;
    }

    running_.store(true);
    logger_.Info("overlay_started");
    MSG msg{};
    while (!stop_requested_.load() && GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    DestroyOverlayWindow();
    logger_.Info("overlay_stopped");
    running_.store(false);
}

bool OverlayController::CreateOverlayWindow(HMODULE module) {
    window_class_name_ = std::wstring(kWindowClassName) + L"." + std::to_wstring(GetCurrentProcessId()) + L"." + std::to_wstring(reinterpret_cast<std::uintptr_t>(this));
    window_instance_ = module != nullptr ? reinterpret_cast<HINSTANCE>(module) : GetModuleHandleW(nullptr);

    WNDCLASSW klass{};
    klass.lpfnWndProc = OverlayController::WindowProc;
    klass.hInstance = window_instance_;
    klass.lpszClassName = window_class_name_.c_str();
    klass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    klass.hbrBackground = nullptr;
    if (RegisterClassW(&klass) == 0) {
        logger_.Warn(std::string("overlay_register_class_failed:") + std::to_string(GetLastError()));
        return false;
    }

    owner_window_ = FindOwnerWindow();
    struct StyleAttempt {
        DWORD ex_style;
        const char* label;
    };
    const StyleAttempt attempts[] = {
        {WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TOOLWINDOW, "overlay_layered"},
        {WS_EX_TOPMOST | WS_EX_TOOLWINDOW, "overlay_plain"},
    };
    DWORD selected_ex_style = 0;
    for (const auto& attempt : attempts) {
        SetLastError(0);
        window_ = CreateWindowExW(
            attempt.ex_style,
            window_class_name_.c_str(),
            L"Diplomacy Trainer Overlay",
            WS_POPUP,
            32,
            32,
            kOverlayWidth,
            kOverlayHeight,
            nullptr,
            nullptr,
            window_instance_,
            this);
        if (window_ != nullptr) {
            selected_ex_style = attempt.ex_style;
            logger_.Info(std::string("overlay_window_created:") + attempt.label);
            break;
        }
        logger_.Warn(std::string("overlay_create_window_failed:") + attempt.label + ":" + std::to_string(GetLastError()));
    }
    if (window_ == nullptr) {
        UnregisterClassW(window_class_name_.c_str(), window_instance_);
        return false;
    }
    if ((selected_ex_style & WS_EX_LAYERED) != 0) {
        SetLayeredWindowAttributes(window_, RGB(0, 0, 0), 246, LWA_ALPHA);
    }
    RefreshSponsorState();
    ResizeOverlayOnThread(overlay_scale_percent_.load());
    ApplyHotkeysOnThread();
    SetTimer(window_, kRefreshTimerId, 500, nullptr);
    ShowWindow(window_, SW_HIDE);
    return true;
}

void OverlayController::DestroyOverlayWindow() {
    DestroySponsorUnlockWindow();
    DestroyUnitEditorWindow();
    if (window_ != nullptr) {
        for (const auto& [id, action] : registered_hotkey_actions_) {
            (void)action;
            UnregisterHotKey(window_, id);
        }
        registered_hotkey_actions_.clear();
        KillTimer(window_, kRefreshTimerId);
        DestroyWindow(window_);
        window_ = nullptr;
    }
    if (!window_class_name_.empty() && window_instance_ != nullptr) {
        UnregisterClassW(window_class_name_.c_str(), window_instance_);
        window_class_name_.clear();
        window_instance_ = nullptr;
    }
}

HWND OverlayController::FindOwnerWindow() const {
    struct SearchState {
        DWORD pid = 0;
        HWND hwnd = nullptr;
    } state{GetCurrentProcessId(), nullptr};

    EnumWindows(
        [](HWND hwnd, LPARAM lparam) -> BOOL {
            auto* search = reinterpret_cast<SearchState*>(lparam);
            DWORD window_pid = 0;
            GetWindowThreadProcessId(hwnd, &window_pid);
            if (window_pid != search->pid || !IsWindowVisible(hwnd) || GetWindow(hwnd, GW_OWNER) != nullptr) {
                return TRUE;
            }
            char title[128] = {};
            GetWindowTextA(hwnd, title, static_cast<int>(sizeof(title)));
            if (title[0] == '\0') {
                return TRUE;
            }
            search->hwnd = hwnd;
            return FALSE;
        },
        reinterpret_cast<LPARAM>(&state));
    return state.hwnd;
}

void OverlayController::SyncOwnerVisibility() {
    if (window_ == nullptr) {
        return;
    }
    if (owner_window_ == nullptr || !IsWindow(owner_window_)) {
        owner_window_ = FindOwnerWindow();
    }
    if (owner_window_ != nullptr && IsIconic(owner_window_)) {
        ShowWindow(window_, SW_HIDE);
        actual_visible_.store(false);
        return;
    }
    if (visible_.load() && !IsWindowVisible(window_)) {
        SetVisibleOnThread(true);
    }
}

void OverlayController::Paint(HWND hwnd) {
    PAINTSTRUCT ps{};
    HDC dc = BeginPaint(hwnd, &ps);
    RECT rect{};
    GetClientRect(hwnd, &rect);
    PaintBuffered(hwnd, dc, rect);
    EndPaint(hwnd, &ps);
}

void OverlayController::PaintBuffered(HWND hwnd, HDC target_dc, const RECT& rect) {
    const int width = std::max(1, static_cast<int>(rect.right - rect.left));
    const int height = std::max(1, static_cast<int>(rect.bottom - rect.top));
    HDC dc = CreateCompatibleDC(target_dc);
    HBITMAP bitmap = CreateCompatibleBitmap(target_dc, width, height);
    HGDIOBJ old_bitmap = SelectObject(dc, bitmap);
    FillRectColor(dc, rect, RGB(7, 10, 12));

    SetMapMode(dc, MM_ANISOTROPIC);
    SetWindowExtEx(dc, kOverlayWidth, kOverlayHeight, nullptr);
    SetViewportExtEx(dc, width, height, nullptr);
    SetViewportOrgEx(dc, 0, 0, nullptr);
    SetBkMode(dc, TRANSPARENT);
    HFONT title_font = MakeFont(L"Bahnschrift SemiBold", 29, FW_SEMIBOLD);
    HFONT section_font = MakeFont(L"Microsoft YaHei UI", 20, FW_SEMIBOLD);
    HFONT label_font = MakeFont(L"Microsoft YaHei UI", 15, FW_MEDIUM);
    HFONT small_font = MakeFont(L"Microsoft YaHei UI", 13, FW_NORMAL);
    HFONT mono_font = MakeFont(L"Consolas", 15, FW_NORMAL);

    const std::string snapshot = SnapshotText();
    const SnapshotView view = ParseSnapshot(snapshot);
    const bool chinese = language_chinese_.load();
    const UiText& text = Text(chinese);

    RECT outer{8, 8, kOverlayWidth - 8, kOverlayHeight - 8};
    DrawRoundPanel(dc, outer, RGB(15, 20, 22), RGB(78, 98, 102));
    FillRectColor(dc, RECT{outer.left + 1, outer.top + 1, outer.right - 1, outer.top + 5}, RGB(88, 218, 225));

    RECT title_rect{24, 20, 560, 52};
    DrawTextBox(dc, L"Diplomacy Trainer DLL", title_rect, RGB(238, 252, 248), title_font, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    RECT subtitle_rect{25, 50, 640, 74};
    DrawTextBox(dc, text.subtitle, subtitle_rect, RGB(132, 158, 163), small_font, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    DrawChip(dc, RECT{610, 24, 696, 64}, text.mode_label, text.mode_value, RGB(106, 235, 151), small_font, label_font);
    DrawChip(dc, RECT{706, 24, 790, 64}, text.hotkey_label, AsciiToWide(HotkeySummary()), RGB(86, 210, 220), small_font, label_font);
    DrawChip(dc, LanguageToggleRect(), text.language_label, text.language_value, RGB(222, 192, 108), small_font, label_font);

    DrawChip(dc, RECT{24, 90, 190, 136}, text.pid_label, AsciiToWide(view.pid), RGB(86, 210, 220), small_font, label_font);
    DrawChip(dc, RECT{202, 90, 370, 136}, text.module_label, view.module.find("loaded") != std::string::npos ? text.loaded : text.not_loaded, RGB(106, 235, 151), small_font, label_font);
    DrawChip(dc, RECT{382, 90, 550, 136}, text.resolved_label, AsciiToWide(view.resolved), RGB(222, 192, 108), small_font, label_font);
    DrawChip(dc, RECT{562, 90, 876, 136}, text.resource_label, view.resource_state.find("ready") != std::string::npos ? text.ready : text.waiting, RGB(176, 138, 236), small_font, label_font);

    const int content_height = OverlayContentHeight(resources_collapsed_, parameters_collapsed_, experimental_collapsed_);
    int scroll_offset = ClampScrollOffset(overlay_scroll_offset_.load(), content_height);
    if (scroll_offset != overlay_scroll_offset_.load()) {
        overlay_scroll_offset_.store(scroll_offset);
    }
    const RECT viewport = ContentViewportRect();
    SaveDC(dc);
    IntersectClipRect(dc, viewport.left, viewport.top, viewport.right, viewport.bottom);

    const RECT resource_section = ResourceSectionRect(resources_collapsed_);
    RECT resource_box = ScrolledRect(resource_section, scroll_offset);
    if (Intersects(resource_box, viewport)) {
        DrawRoundPanel(dc, resource_box, RGB(22, 28, 31), RGB(48, 62, 66));
        DrawSectionTitleWithToggle(dc, text.resources_title, resource_box, resources_collapsed_, text, section_font, small_font);
        if (resources_collapsed_) {
            DrawTextBox(dc, text.resource_write_hint, RECT{resource_box.left + 170, resource_box.top + 12, resource_box.right - 96, resource_box.top + 34}, RGB(132, 158, 163), small_font, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        } else {
            const RECT batch_apply = ResourceBatchApplyRect(resource_box);
            DrawTextBox(dc, text.resource_write_hint, RECT{resource_box.left + 188, resource_box.top + 12, batch_apply.left - 8, resource_box.top + 34}, RGB(132, 158, 163), small_font, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            DrawRoundPanel(dc, batch_apply, RGB(28, 54, 49), RGB(106, 235, 151));
            DrawTextBox(dc, text.apply_all, batch_apply, RGB(208, 255, 223), small_font, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            RECT header_rect = ScrolledRect(RECT{44, resource_section.top + 38, 834, resource_section.top + 58}, scroll_offset);
            DrawTextBox(dc, text.name_header, RECT{header_rect.left, header_rect.top, header_rect.left + 120, header_rect.bottom}, RGB(132, 158, 163), small_font, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            DrawTextBox(dc, text.current_header, RECT{header_rect.left + 300, header_rect.top, header_rect.left + 420, header_rect.bottom}, RGB(132, 158, 163), small_font, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            DrawTextBox(dc, text.new_value_header, RECT{header_rect.right - 278, header_rect.top, header_rect.right - 154, header_rect.bottom}, RGB(132, 158, 163), small_font, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

            const auto resource_order = ResourceOrder();
            for (int index = 0; index < static_cast<int>(resource_order.size()); ++index) {
                const std::string& name = resource_order[index];
                RECT row_base = ResourceRowRect(resource_section.top, index);
                RECT row = ScrolledRect(row_base, scroll_offset);
                const bool ready = StateActive(view.resources, name);
                const auto value_it = view.resource_values.find(name);
                const std::string current_value = value_it == view.resource_values.end() ? "-" : value_it->second;
                if (focused_resource_ != name && !current_value.empty() && current_value != "-") {
                    resource_inputs_[name] = current_value;
                }
                if (!resource_inputs_.contains(name)) {
                    resource_inputs_[name] = current_value == "-" ? "0" : current_value;
                }

                DrawRoundPanel(dc, row, RGB(18, 24, 27), ready ? RGB(62, 93, 79) : RGB(48, 58, 60));
                RECT dot{row.left + 10, row.top + 11, row.left + 22, row.top + 23};
                DrawStateDot(dc, dot, ready);
                DrawTextBox(dc, ResourceLabel(name, chinese), RECT{row.left + 32, row.top, row.left + 260, row.bottom}, ready ? RGB(232, 245, 241) : RGB(164, 178, 178), label_font, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
                DrawTextBox(dc, current_value, RECT{row.left + 300, row.top, row.left + 430, row.bottom}, ready ? RGB(126, 240, 160) : RGB(126, 138, 140), mono_font, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

                RECT input = ScrolledRect(ResourceInputRect(resource_section.top, index), scroll_offset);
                DrawRoundPanel(dc, input, focused_resource_ == name ? RGB(30, 42, 45) : RGB(14, 18, 20), focused_resource_ == name ? RGB(88, 218, 225) : RGB(56, 68, 72));
                DrawTextBox(dc, resource_inputs_[name], RECT{input.left + 8, input.top, input.right - 8, input.bottom}, RGB(238, 252, 248), mono_font, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

                RECT apply = ScrolledRect(ResourceApplyRect(resource_section.top, index), scroll_offset);
                DrawRoundPanel(dc, apply, ready ? RGB(28, 54, 49) : RGB(35, 39, 41), ready ? RGB(106, 235, 151) : RGB(76, 86, 88));
                DrawTextBox(dc, text.apply, apply, ready ? RGB(208, 255, 223) : RGB(126, 138, 140), label_font, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            }
        }
    }

    const RECT parameter_section = ParameterSectionRect(resources_collapsed_, parameters_collapsed_);
    RECT parameter_box = ScrolledRect(parameter_section, scroll_offset);
    if (Intersects(parameter_box, viewport)) {
        DrawRoundPanel(dc, parameter_box, RGB(22, 28, 31), RGB(48, 62, 66));
        DrawSectionTitleWithToggle(dc, text.features_title, parameter_box, parameters_collapsed_, text, section_font, small_font);
        if (parameters_collapsed_) {
            DrawTextBox(dc, text.parameter_hint, RECT{parameter_box.left + 150, parameter_box.top + 12, parameter_box.right - 96, parameter_box.top + 34}, RGB(222, 192, 108), small_font, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        } else {
            DrawTextBox(dc, text.parameter_hint, RECT{parameter_box.left + 158, parameter_box.top + 12, parameter_box.right - 96, parameter_box.top + 34}, RGB(222, 192, 108), small_font, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            RECT param_title = ScrolledRect(RECT{44, parameter_section.top + 36, 834, parameter_section.top + 56}, scroll_offset);
            DrawTextBox(dc, text.parameters_title, param_title, RGB(132, 158, 163), small_font, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            const auto parameter_order = ParameterOrder();
            for (int index = 0; index < static_cast<int>(parameter_order.size()); ++index) {
                const std::string& name = parameter_order[index];
                RECT row_base = ParameterRowRect(parameter_section.top, index);
                RECT row = ScrolledRect(row_base, scroll_offset);
                const auto value_it = view.parameter_values.find(name);
                const std::string current_value = value_it == view.parameter_values.end() ? "1" : value_it->second;
                const auto state_it = view.parameter_states.find(name);
                const std::string state = state_it == view.parameter_states.end() ? "runtime-ready" : state_it->second;
                if (focused_parameter_ != name && !current_value.empty()) {
                    parameter_inputs_[name] = current_value;
                }
                if (!parameter_inputs_.contains(name)) {
                    parameter_inputs_[name] = current_value;
                }

                const bool confirmed = state == "confirmed" || state == "runtime-ready";
                DrawRoundPanel(dc, row, RGB(18, 24, 27), confirmed ? RGB(62, 93, 79) : RGB(76, 67, 47));
                DrawTextBox(dc, ParameterLabel(name, chinese), RECT{row.left + 12, row.top + 4, row.left + 292, row.top + 24}, RGB(232, 245, 241), label_font, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
                DrawPill(dc,
                    RECT{row.left + 12, row.top + 29, row.left + 250, row.bottom - 5},
                    AsciiToWide(state),
                    confirmed ? RGB(26, 68, 50) : RGB(55, 45, 31),
                    confirmed ? RGB(106, 235, 151) : RGB(156, 126, 64),
                    confirmed ? RGB(166, 255, 194) : RGB(238, 204, 128),
                    small_font);

                RECT slider_base = ParameterSliderRect(parameter_section.top, index);
                RECT slider = ScrolledRect(slider_base, scroll_offset);
                DrawRoundPanel(dc, slider, RGB(15, 20, 22), RGB(56, 68, 72));
                double slider_value = 1.0;
                try {
                    slider_value = ParseDoubleOrOne(parameter_inputs_[name]);
                } catch (...) {
                    slider_value = 1.0;
                }
                const int slider_width = static_cast<int>(slider.right - slider.left);
                const int fill_width = std::clamp(
                    static_cast<int>((std::clamp(slider_value, 1.0, 10.0) - 1.0) / 9.0 * slider_width),
                    0,
                    slider_width);
                RECT fill{slider.left, slider.top, slider.left + fill_width, slider.bottom};
                FillRectColor(dc, fill, confirmed ? RGB(106, 235, 151) : RGB(222, 192, 108));

                RECT input = ScrolledRect(ParameterInputRect(parameter_section.top, index), scroll_offset);
                DrawRoundPanel(dc, input, focused_parameter_ == name ? RGB(30, 42, 45) : RGB(14, 18, 20), focused_parameter_ == name ? RGB(88, 218, 225) : RGB(56, 68, 72));
                DrawTextBox(dc, parameter_inputs_[name], RECT{input.left + 5, input.top, input.right - 5, input.bottom}, RGB(238, 252, 248), mono_font, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

                RECT apply = ScrolledRect(ParameterApplyRect(parameter_section.top, index), scroll_offset);
                DrawRoundPanel(dc, apply, RGB(35, 39, 41), RGB(222, 192, 108));
                DrawTextBox(dc, text.apply, apply, RGB(255, 233, 173), label_font, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            }
        }
    }

    const RECT experimental_section = ExperimentalSectionRect(resources_collapsed_, parameters_collapsed_, experimental_collapsed_);
    RECT experimental_box = ScrolledRect(experimental_section, scroll_offset);
    if (Intersects(experimental_box, viewport)) {
        DrawRoundPanel(dc, experimental_box, RGB(22, 28, 31), RGB(48, 62, 66));
        DrawSectionTitleWithToggle(dc, text.experimental_title, experimental_box, experimental_collapsed_, text, section_font, small_font);
        if (experimental_collapsed_) {
            DrawTextBox(dc, text.experimental_hint, RECT{experimental_box.left + 190, experimental_box.top + 12, experimental_box.right - 96, experimental_box.top + 34}, RGB(222, 192, 108), small_font, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        } else {
            DrawTextBox(dc, text.experimental_hint, RECT{experimental_box.left + 214, experimental_box.top + 12, experimental_box.right - 96, experimental_box.top + 34}, RGB(222, 192, 108), small_font, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            const bool research_active = StateActive(view.hooks, "research_instant");
            RECT research = ScrolledRect(ResearchToggleRect(experimental_section.top), scroll_offset);
            DrawRoundPanel(dc, research, research_active ? RGB(38, 79, 59) : RGB(28, 34, 36), research_active ? RGB(106, 235, 151) : RGB(86, 105, 108));
            DrawTextBox(dc, research_active ? text.research_on : text.research_off, research, research_active ? RGB(218, 255, 230) : RGB(230, 241, 238), label_font, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            RECT feature_note = ScrolledRect(RECT{44, experimental_section.top + 98, 834, experimental_section.top + 116}, scroll_offset);
            DrawTextBox(dc, text.click_to_toggle, feature_note, RGB(132, 158, 163), small_font, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

            RECT interface_title = ScrolledRect(RECT{44, experimental_section.top + 126, 834, experimental_section.top + 146}, scroll_offset);
            DrawTextBox(dc, text.interface_title, interface_title, RGB(132, 158, 163), small_font, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            const auto expansion_order = ExpansionInterfaceOrder();
            for (int index = 0; index < static_cast<int>(expansion_order.size()); ++index) {
                const std::string& name = expansion_order[index];
                const bool managed = IsManagedExpansionInterface(name);
                const bool active = managed && StateActive(view.managed_features, name);
                DrawExpansionSlot(dc,
                    ScrolledRect(ExpansionSlotRect(experimental_section.top, index), scroll_offset),
                    ExpansionInterfaceLabel(name, chinese),
                    managed ? ManagedExpansionStateLabel(active, chinese) : std::wstring(text.signature_gate),
                    small_font,
                    small_font,
                    managed,
                    active);
            }
        }
    }

    const RECT log_section = LogSectionRect(resources_collapsed_, parameters_collapsed_, experimental_collapsed_);
    DrawLogPanel(dc, logger_, ScrolledRect(log_section, scroll_offset), section_font, mono_font, small_font, chinese);
    RestoreDC(dc, -1);

    DrawScrollbar(dc, content_height, scroll_offset);

    RECT message_rect{24, 606, 724, 632};
    const std::string message = last_message_.empty() ? view.safety : last_message_;
    DrawTextBox(dc, message, message_rect, RGB(145, 164, 168), small_font, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    RECT unit_editor = UnitEditorButtonRect();
    const bool sponsor_active = sponsor_active_;
    DrawRoundPanel(
        dc,
        unit_editor,
        sponsor_active ? RGB(31, 50, 66) : RGB(51, 43, 26),
        sponsor_active ? RGB(88, 218, 225) : RGB(222, 192, 108));
    DrawTextBox(dc,
        language_chinese_.load() ? L"\u5175\u79cd\u7f16\u8f91" : L"Unit Editor",
        RECT{unit_editor.left, unit_editor.top + 1, unit_editor.right, unit_editor.top + 20},
        RGB(216, 246, 252),
        small_font,
        DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    DrawTextBox(dc,
        sponsor_active
            ? (language_chinese_.load() ? L"\u8d5e\u52a9\u5df2\u89e3\u9501" : L"Sponsor active")
            : (language_chinese_.load() ? L"\u9700\u8d5e\u52a9\u89e3\u9501" : L"Sponsor required"),
        RECT{unit_editor.left, unit_editor.top + 17, unit_editor.right, unit_editor.bottom - 1},
        sponsor_active ? RGB(166, 255, 194) : RGB(255, 222, 139),
        small_font,
        DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    RECT exit = ExitButtonRect();
    DrawRoundPanel(dc, exit, RGB(75, 35, 38), RGB(196, 92, 94));
    DrawTextBox(dc, text.exit_label, exit, RGB(255, 224, 222), label_font, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    RECT footer_rect{24, 638, exit.left - 190, 660};
    DrawTextBox(dc, text.footer,
        footer_rect,
        RGB(115, 137, 142),
        small_font,
        DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    DrawTextBox(dc, text.resize_hint, RECT{exit.left - 176, 638, exit.left - 12, 660}, RGB(132, 158, 163), small_font, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    DrawResizeGrip(dc, ResizeGripRect());

    DeleteObject(mono_font);
    DeleteObject(small_font);
    DeleteObject(label_font);
    DeleteObject(section_font);
    DeleteObject(title_font);
    SetMapMode(dc, MM_TEXT);
    BitBlt(target_dc, 0, 0, width, height, dc, 0, 0, SRCCOPY);
    SelectObject(dc, old_bitmap);
    DeleteObject(bitmap);
    DeleteDC(dc);
}

void OverlayController::SetVisibleOnThread(bool visible) {
    visible_.store(visible);
    if (window_ == nullptr) {
        return;
    }
    if (visible && owner_window_ != nullptr && IsIconic(owner_window_)) {
        ShowWindow(window_, SW_HIDE);
        actual_visible_.store(false);
        return;
    }
    ShowWindow(window_, visible ? SW_SHOW : SW_HIDE);
    actual_visible_.store(visible);
    if (visible) {
        int x = 32;
        int y = 32;
        const int scale_percent = ClampScalePercent(overlay_scale_percent_.load());
        const int width = ScaleDimension(kOverlayWidth, scale_percent);
        const int height = ScaleDimension(kOverlayHeight, scale_percent);
        if (owner_window_ != nullptr && IsWindow(owner_window_)) {
            RECT owner{};
            if (GetWindowRect(owner_window_, &owner)) {
                x = owner.left + 32;
                y = owner.top + 32;
            }
        }
        SetWindowPos(window_, HWND_TOPMOST, x, y, width, height, SWP_SHOWWINDOW);
        SetForegroundWindow(window_);
        SetFocus(window_);
        InvalidateRect(window_, nullptr, TRUE);
    }
}

void OverlayController::ApplyHotkeysOnThread() {
    if (window_ == nullptr) {
        return;
    }
    for (const auto& [id, action] : registered_hotkey_actions_) {
        (void)action;
        UnregisterHotKey(window_, id);
    }
    registered_hotkey_actions_.clear();

    std::vector<OverlayHotkeyBinding> bindings;
    {
        std::lock_guard lock(mutex_);
        bindings = configured_hotkeys_;
    }
    for (const auto& binding : bindings) {
        if (binding.key == 0 || binding.registration_id == 0) {
            continue;
        }
        if (RegisterHotKey(window_, binding.registration_id, binding.modifiers, binding.key) == 0) {
            logger_.Warn(std::string("hotkey_registration_failed:") + binding.action_id + ":" + binding.binding);
            continue;
        }
        registered_hotkey_actions_[binding.registration_id] = binding.action_id;
    }
}

void OverlayController::ToggleSectionOnThread(std::string_view section) {
    if (section == "resources") {
        resources_collapsed_ = !resources_collapsed_;
        last_message_ = resources_collapsed_ ? "Resource editor collapsed." : "Resource editor expanded.";
    } else if (section == "parameters") {
        parameters_collapsed_ = !parameters_collapsed_;
        last_message_ = parameters_collapsed_ ? "Multipliers collapsed." : "Multipliers expanded.";
    } else if (section == "experimental") {
        experimental_collapsed_ = !experimental_collapsed_;
        last_message_ = experimental_collapsed_ ? "Experimental hooks collapsed." : "Experimental hooks expanded.";
    }
    overlay_scroll_offset_.store(ClampScrollOffset(
        overlay_scroll_offset_.load(),
        OverlayContentHeight(resources_collapsed_, parameters_collapsed_, experimental_collapsed_)));
    focused_resource_.clear();
    focused_parameter_.clear();
    if (window_ != nullptr) {
        InvalidateRect(window_, nullptr, FALSE);
    }
}

void OverlayController::ResizeOverlayOnThread(int scale_percent) {
    const int clamped = ClampScalePercent(scale_percent);
    overlay_scale_percent_.store(clamped);
    if (window_ == nullptr) {
        return;
    }

    RECT window_rect{};
    GetWindowRect(window_, &window_rect);
    const int x = window_rect.left;
    const int y = window_rect.top;
    const int width = ScaleDimension(kOverlayWidth, clamped);
    const int height = ScaleDimension(kOverlayHeight, clamped);
    SetWindowPos(window_, HWND_TOPMOST, x, y, width, height, SWP_NOACTIVATE);
    if (IsWindowVisible(window_)) {
        last_message_ = "Overlay scale " + std::to_string(clamped) + "%";
    }
    InvalidateRect(window_, nullptr, TRUE);
}

void OverlayController::HandleMouseDown(int x, int y) {
    const POINT point = ClientToDesignPoint(window_, x, y);
    x = point.x;
    y = point.y;

    if (ContainsPoint(ResizeGripRect(), x, y)) {
        resizing_overlay_ = true;
        focused_resource_.clear();
        focused_parameter_.clear();
        SetCapture(window_);
        last_message_ = "Drag to resize overlay.";
        InvalidateRect(window_, nullptr, FALSE);
        return;
    }

    const std::string snapshot = SnapshotText();
    const SnapshotView view = ParseSnapshot(snapshot);
    const auto resources = ResourceOrder();
    const auto parameters = ParameterOrder();
    const int content_height = OverlayContentHeight(resources_collapsed_, parameters_collapsed_, experimental_collapsed_);
    const int scroll_offset = ClampScrollOffset(overlay_scroll_offset_.load(), content_height);
    overlay_scroll_offset_.store(scroll_offset);

    if (ContainsPoint(ExitButtonRect(), x, y)) {
        focused_resource_.clear();
        focused_parameter_.clear();
        if (action_handler_) {
            const auto result = action_handler_(OverlayActionRequest{"shutdown", {}, 0, false});
            last_message_ = result.ok ? result.message : ("Failed: " + result.message);
        }
        InvalidateRect(window_, nullptr, FALSE);
        return;
    }

    if (ContainsPoint(UnitEditorButtonRect(), x, y)) {
        focused_resource_.clear();
        focused_parameter_.clear();
        OpenUnitEditorOnThread();
        InvalidateRect(window_, nullptr, FALSE);
        return;
    }

    if (ContainsPoint(LanguageToggleRect(), x, y)) {
        const bool chinese = !language_chinese_.load();
        language_chinese_.store(chinese);
        logger_.Info(chinese ? "overlay_language:zh-CN" : "overlay_language:en-US");
        last_message_ = chinese ? "Language switched to Chinese." : "Language switched to English.";
        focused_resource_.clear();
        focused_parameter_.clear();
        if (unit_editor_window_ != nullptr) {
            SetWindowTextW(unit_editor_window_, UnitEditorWindowTitle(chinese));
            InvalidateRect(unit_editor_window_, nullptr, FALSE);
        }
        if (sponsor_unlock_window_ != nullptr) {
            SetWindowTextW(sponsor_unlock_window_, SponsorUnlockWindowTitle(chinese));
            InvalidateRect(sponsor_unlock_window_, nullptr, FALSE);
        }
        SetFocus(window_);
        InvalidateRect(window_, nullptr, FALSE);
        return;
    }

    if (ContainsPoint(ScrollTrackRect(), x, y)) {
        const RECT track = ScrollTrackRect();
        const RECT viewport = ContentViewportRect();
        const int viewport_height = viewport.bottom - viewport.top;
        const int max_scroll = std::max(0, content_height - viewport_height);
        const int track_height = std::max(1, static_cast<int>(track.bottom - track.top));
        const int track_y = std::clamp(static_cast<int>(y - track.top), 0, track_height);
        overlay_scroll_offset_.store(ClampScrollOffset(MulDiv(track_y, max_scroll, track_height), content_height));
        focused_resource_.clear();
        focused_parameter_.clear();
        InvalidateRect(window_, nullptr, FALSE);
        return;
    }

    if (!ContainsPoint(ContentViewportRect(), x, y)) {
        focused_resource_.clear();
        focused_parameter_.clear();
        SetFocus(window_);
        InvalidateRect(window_, nullptr, FALSE);
        return;
    }

    const int content_y = y + scroll_offset;
    const RECT resource_section = ResourceSectionRect(resources_collapsed_);
    const RECT parameter_section = ParameterSectionRect(resources_collapsed_, parameters_collapsed_);
    const RECT experimental_section = ExperimentalSectionRect(resources_collapsed_, parameters_collapsed_, experimental_collapsed_);
    if (ContainsPoint(SectionToggleRect(resource_section), x, content_y)) {
        resources_collapsed_ = !resources_collapsed_;
        focused_resource_.clear();
        focused_parameter_.clear();
        overlay_scroll_offset_.store(ClampScrollOffset(scroll_offset, OverlayContentHeight(resources_collapsed_, parameters_collapsed_, experimental_collapsed_)));
        last_message_ = resources_collapsed_ ? "Resource editor collapsed." : "Resource editor expanded.";
        InvalidateRect(window_, nullptr, FALSE);
        return;
    }
    if (ContainsPoint(SectionToggleRect(parameter_section), x, content_y)) {
        parameters_collapsed_ = !parameters_collapsed_;
        focused_resource_.clear();
        focused_parameter_.clear();
        overlay_scroll_offset_.store(ClampScrollOffset(scroll_offset, OverlayContentHeight(resources_collapsed_, parameters_collapsed_, experimental_collapsed_)));
        last_message_ = parameters_collapsed_ ? "Multipliers collapsed." : "Multipliers expanded.";
        InvalidateRect(window_, nullptr, FALSE);
        return;
    }
    if (ContainsPoint(SectionToggleRect(experimental_section), x, content_y)) {
        experimental_collapsed_ = !experimental_collapsed_;
        focused_resource_.clear();
        focused_parameter_.clear();
        overlay_scroll_offset_.store(ClampScrollOffset(scroll_offset, OverlayContentHeight(resources_collapsed_, parameters_collapsed_, experimental_collapsed_)));
        last_message_ = experimental_collapsed_ ? "Experimental hooks collapsed." : "Experimental hooks expanded.";
        InvalidateRect(window_, nullptr, FALSE);
        return;
    }

    if (!resources_collapsed_ && ContainsPoint(ResourceBatchApplyRect(resource_section), x, content_y)) {
        focused_resource_.clear();
        focused_parameter_.clear();
        ApplyResourceBatchValues();
        InvalidateRect(window_, nullptr, FALSE);
        return;
    }

    if (const auto index = FindResourceIndexAtInput(x, content_y, resource_section.top, resources_collapsed_); index.has_value()) {
        focused_resource_ = resources[*index];
        focused_parameter_.clear();
        const auto value_it = view.resource_values.find(focused_resource_);
        if (value_it != view.resource_values.end() && (resource_inputs_[focused_resource_].empty() || resource_inputs_[focused_resource_] == "-")) {
            resource_inputs_[focused_resource_] = value_it->second == "-" ? "0" : value_it->second;
        }
        last_message_ = "Editing " + focused_resource_ + ". Press Enter or Apply.";
        SetFocus(window_);
        InvalidateRect(window_, nullptr, FALSE);
        return;
    }

    if (const auto index = FindResourceIndexAtApply(x, content_y, resource_section.top, resources_collapsed_); index.has_value()) {
        focused_resource_ = resources[*index];
        focused_parameter_.clear();
        ApplyResourceValue(focused_resource_);
        InvalidateRect(window_, nullptr, FALSE);
        return;
    }

    if (const auto index = FindParameterIndexAtInput(x, content_y, parameter_section.top, parameters_collapsed_); index.has_value()) {
        focused_parameter_ = parameters[*index];
        focused_resource_.clear();
        const auto value_it = view.parameter_values.find(focused_parameter_);
        if (value_it != view.parameter_values.end() && parameter_inputs_[focused_parameter_].empty()) {
            parameter_inputs_[focused_parameter_] = value_it->second;
        }
        last_message_ = "Editing " + focused_parameter_ + ". Press Enter or Apply.";
        SetFocus(window_);
        InvalidateRect(window_, nullptr, FALSE);
        return;
    }

    if (const auto index = FindParameterIndexAtSlider(x, content_y, parameter_section.top, parameters_collapsed_); index.has_value()) {
        focused_parameter_ = parameters[*index];
        focused_resource_.clear();
        parameter_inputs_[focused_parameter_] = FormatParameterValue(SliderValueFromPoint(ParameterSliderRect(parameter_section.top, *index), x));
        ApplyFeatureParam(focused_parameter_);
        InvalidateRect(window_, nullptr, FALSE);
        return;
    }

    if (const auto index = FindParameterIndexAtApply(x, content_y, parameter_section.top, parameters_collapsed_); index.has_value()) {
        focused_parameter_ = parameters[*index];
        focused_resource_.clear();
        ApplyFeatureParam(focused_parameter_);
        InvalidateRect(window_, nullptr, FALSE);
        return;
    }

    if (ContainsPoint(ResearchToggleRect(experimental_section.top), x, content_y) && !experimental_collapsed_) {
        focused_resource_.clear();
        focused_parameter_.clear();
        const bool active = StateActive(view.hooks, "research_instant");
        if (action_handler_) {
            const auto result = action_handler_(OverlayActionRequest{"hook.toggle", "research_instant", 0, !active});
            last_message_ = result.ok ? result.message : ("Failed: " + result.message);
        }
        InvalidateRect(window_, nullptr, FALSE);
        return;
    }

    if (const auto index = FindExpansionIndexAtSlot(x, content_y, experimental_section.top, experimental_collapsed_); index.has_value()) {
        focused_resource_.clear();
        focused_parameter_.clear();
        const auto expansion_order = ExpansionInterfaceOrder();
        const std::string& name = expansion_order[*index];
        if (!IsManagedExpansionInterface(name)) {
            last_message_ = name + " is locked behind signature gate.";
            InvalidateRect(window_, nullptr, FALSE);
            return;
        }
        const bool active = StateActive(view.managed_features, name);
        if (action_handler_) {
            const auto result = action_handler_(OverlayActionRequest{"feature.toggle", name, 0, !active});
            last_message_ = result.ok ? result.message : ("Failed: " + result.message);
        }
        InvalidateRect(window_, nullptr, FALSE);
        return;
    }

    focused_resource_.clear();
    focused_parameter_.clear();
    SetFocus(window_);
    InvalidateRect(window_, nullptr, FALSE);
}

void OverlayController::HandleMouseMove(int x, int y) {
    if (resizing_overlay_) {
        const int desired_scale = std::max(
            MulDiv(std::max(1, x), 100, kOverlayWidth),
            MulDiv(std::max(1, y), 100, kOverlayHeight));
        ResizeOverlayOnThread(desired_scale);
        return;
    }

    const POINT point = ClientToDesignPoint(window_, x, y);
    SetCursor(LoadCursorW(nullptr, ContainsPoint(ResizeGripRect(), point.x, point.y) ? IDC_SIZENWSE : IDC_ARROW));
}

void OverlayController::HandleMouseUp() {
    if (!resizing_overlay_) {
        return;
    }
    resizing_overlay_ = false;
    ReleaseCapture();
    last_message_ = "Overlay resized to " + std::to_string(ClampScalePercent(overlay_scale_percent_.load())) + "%.";
    InvalidateRect(window_, nullptr, FALSE);
}

void OverlayController::HandleMouseWheel(int delta) {
    if (delta == 0) {
        return;
    }
    const int content_height = OverlayContentHeight(resources_collapsed_, parameters_collapsed_, experimental_collapsed_);
    const int current = ClampScrollOffset(overlay_scroll_offset_.load(), content_height);
    const int step = delta > 0 ? -64 : 64;
    overlay_scroll_offset_.store(ClampScrollOffset(current + step, content_height));
    InvalidateRect(window_, nullptr, FALSE);
}

void OverlayController::HandleKeyDown(WPARAM key) {
    if (!focused_resource_.empty() || !focused_parameter_.empty()) {
        return;
    }
    const int content_height = OverlayContentHeight(resources_collapsed_, parameters_collapsed_, experimental_collapsed_);
    const int current = ClampScrollOffset(overlay_scroll_offset_.load(), content_height);
    const RECT viewport = ContentViewportRect();
    const int page = std::max(64, static_cast<int>(viewport.bottom - viewport.top) - 48);
    if (key == VK_NEXT) {
        overlay_scroll_offset_.store(ClampScrollOffset(current + page, content_height));
        InvalidateRect(window_, nullptr, FALSE);
    } else if (key == VK_PRIOR) {
        overlay_scroll_offset_.store(ClampScrollOffset(current - page, content_height));
        InvalidateRect(window_, nullptr, FALSE);
    } else if (key == VK_HOME) {
        overlay_scroll_offset_.store(0);
        InvalidateRect(window_, nullptr, FALSE);
    } else if (key == VK_END) {
        overlay_scroll_offset_.store(ClampScrollOffset(content_height, content_height));
        InvalidateRect(window_, nullptr, FALSE);
    }
}

void OverlayController::HandleChar(WPARAM ch) {
    if (focused_resource_.empty() && focused_parameter_.empty()) {
        return;
    }
    if (!focused_resource_.empty()) {
        std::string& text = resource_inputs_[focused_resource_];
        if (ch == VK_RETURN) {
            ApplyResourceValue(focused_resource_);
        } else if (ch == VK_BACK) {
            if (!text.empty()) {
                text.pop_back();
            }
        } else if (ch == '-' && text.empty()) {
            text.push_back('-');
        } else if (std::isdigit(static_cast<unsigned char>(ch)) != 0 && text.size() < 10) {
            text.push_back(static_cast<char>(ch));
        }
    } else if (!focused_parameter_.empty()) {
        std::string& text = parameter_inputs_[focused_parameter_];
        if (ch == VK_RETURN) {
            ApplyFeatureParam(focused_parameter_);
        } else if (ch == VK_BACK) {
            if (!text.empty()) {
                text.pop_back();
            }
        } else if (ch == '.' && text.find('.') == std::string::npos && text.size() < 5) {
            if (text.empty()) {
                text.push_back('0');
            }
            text.push_back('.');
        } else if (std::isdigit(static_cast<unsigned char>(ch)) != 0 && text.size() < 5) {
            text.push_back(static_cast<char>(ch));
        }
    }
    InvalidateRect(window_, nullptr, FALSE);
}

void OverlayController::ApplyResourceValue(const std::string& name) {
    if (!action_handler_) {
        last_message_ = "Overlay action handler is not available.";
        return;
    }
    try {
        const int value = ParseIntegerOrZero(resource_inputs_[name]);
        const auto result = action_handler_(OverlayActionRequest{"resource.write", name, static_cast<double>(value), false});
        last_message_ = result.ok ? result.message : ("Failed: " + result.message);
    } catch (...) {
        last_message_ = "Invalid number for " + name + ".";
    }
}

void OverlayController::ApplyResourceBatchValues() {
    if (!action_handler_) {
        last_message_ = "Overlay action handler is not available.";
        return;
    }

    const SnapshotView view = ParseSnapshot(SnapshotText());
    std::map<std::string, double> values;
    try {
        for (const std::string& name : ResourceOrder()) {
            if (!StateActive(view.resources, name)) {
                continue;
            }
            const auto input = resource_inputs_.find(name);
            if (input == resource_inputs_.end() || input->second.empty() || input->second == "-") {
                continue;
            }
            values[name] = static_cast<double>(ParseIntegerOrZero(input->second));
        }
    } catch (...) {
        last_message_ = "Invalid resource number in batch.";
        return;
    }

    if (values.empty()) {
        last_message_ = "No ready resource values to apply.";
        return;
    }

    OverlayActionRequest request;
    request.command = "resource.batchWrite";
    request.values = std::move(values);
    const auto result = action_handler_(request);
    last_message_ = result.ok ? result.message : ("Failed: " + result.message);
}

void OverlayController::ApplyFeatureParam(const std::string& name) {
    if (!action_handler_) {
        last_message_ = "Overlay action handler is not available.";
        return;
    }
    try {
        const double value = ParseDoubleOrOne(parameter_inputs_[name]);
        const auto result = action_handler_(OverlayActionRequest{"feature.param.set", name, value, false});
        last_message_ = result.ok ? result.message : ("Failed: " + result.message);
    } catch (...) {
        last_message_ = "Invalid multiplier for " + name + ".";
    }
}

void OverlayController::OpenSponsorUnlockOnThread() {
    RefreshSponsorState();
    if (sponsor_unlock_window_ == nullptr && !CreateSponsorUnlockWindow()) {
        last_message_ = "Failed to create sponsor unlock window.";
        return;
    }
    SetWindowTextW(sponsor_unlock_window_, SponsorUnlockWindowTitle(language_chinese_.load()));
    ShowWindow(sponsor_unlock_window_, SW_SHOW);
    SetForegroundWindow(sponsor_unlock_window_);
    SetFocus(sponsor_unlock_window_);
    InvalidateRect(sponsor_unlock_window_, nullptr, TRUE);
}

void OverlayController::CloseSponsorUnlockOnThread() {
    if (sponsor_unlock_window_ == nullptr) {
        return;
    }
    ShowWindow(sponsor_unlock_window_, SW_HIDE);
    sponsor_key_focused_ = false;
    sponsor_key_input_.clear();
}

bool OverlayController::CreateSponsorUnlockWindow() {
    if (window_instance_ == nullptr) {
        window_instance_ = GetModuleHandleW(nullptr);
    }
    sponsor_unlock_class_name_ = std::wstring(kWindowClassName)
        + L".SponsorUnlock."
        + std::to_wstring(GetCurrentProcessId())
        + L"."
        + std::to_wstring(reinterpret_cast<std::uintptr_t>(this));

    WNDCLASSW klass{};
    klass.lpfnWndProc = OverlayController::WindowProc;
    klass.hInstance = window_instance_;
    klass.lpszClassName = sponsor_unlock_class_name_.c_str();
    klass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    klass.hbrBackground = nullptr;
    if (RegisterClassW(&klass) == 0) {
        logger_.Warn(std::string("sponsor_unlock_register_class_failed:") + std::to_string(GetLastError()));
        return false;
    }

    int x = 128;
    int y = 128;
    if (window_ != nullptr) {
        RECT overlay_rect{};
        if (GetWindowRect(window_, &overlay_rect)) {
            x = overlay_rect.right + 16;
            y = overlay_rect.top;
        }
    }
    sponsor_unlock_window_ = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
        sponsor_unlock_class_name_.c_str(),
        SponsorUnlockWindowTitle(language_chinese_.load()),
        WS_CAPTION | WS_SYSMENU,
        x,
        y,
        kSponsorUnlockWidth,
        kSponsorUnlockHeight,
        nullptr,
        nullptr,
        window_instance_,
        this);
    if (sponsor_unlock_window_ == nullptr) {
        logger_.Warn(std::string("sponsor_unlock_create_window_failed:") + std::to_string(GetLastError()));
        UnregisterClassW(sponsor_unlock_class_name_.c_str(), window_instance_);
        sponsor_unlock_class_name_.clear();
        return false;
    }
    logger_.Info("sponsor_unlock_window_created");
    return true;
}

void OverlayController::DestroySponsorUnlockWindow() {
    if (sponsor_unlock_window_ != nullptr) {
        DestroyWindow(sponsor_unlock_window_);
        sponsor_unlock_window_ = nullptr;
    }
    if (!sponsor_unlock_class_name_.empty() && window_instance_ != nullptr) {
        UnregisterClassW(sponsor_unlock_class_name_.c_str(), window_instance_);
        sponsor_unlock_class_name_.clear();
    }
}

void OverlayController::PaintSponsorUnlock(HWND hwnd) {
    PAINTSTRUCT ps{};
    HDC dc = BeginPaint(hwnd, &ps);
    RECT client{};
    GetClientRect(hwnd, &client);
    FillRectColor(dc, client, RGB(10, 14, 16));
    SetBkMode(dc, TRANSPARENT);

    const bool chinese = language_chinese_.load();
    HFONT title_font = MakeFont(chinese ? L"Microsoft YaHei UI" : L"Bahnschrift SemiBold", 26, FW_SEMIBOLD);
    HFONT label_font = MakeFont(L"Microsoft YaHei UI", 16, FW_MEDIUM);
    HFONT small_font = MakeFont(L"Microsoft YaHei UI", 14, FW_NORMAL);
    HFONT mono_font = MakeFont(L"Consolas", 15, FW_NORMAL);
    RECT outer{8, 8, client.right - 8, client.bottom - 8};
    DrawRoundPanel(dc, outer, RGB(17, 23, 26), RGB(74, 94, 100));
    FillRectColor(dc, RECT{outer.left + 1, outer.top + 1, outer.right - 1, outer.top + 5}, RGB(222, 192, 108));
    DrawTextBox(dc,
        chinese ? L"\u8d5e\u52a9\u89e3\u9501" : L"Sponsor Unlock",
        RECT{28, 24, client.right - 28, 58},
        RGB(248, 239, 210),
        title_font,
        DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    DrawTextBox(dc,
        chinese
            ? L"\u4eba\u7269\u7f16\u8f91\u5668\u4e3a\u8d5e\u52a9\u9ad8\u7ea7\u529f\u80fd\uff0c\u652f\u6301\u901a\u7528\u8d5e\u52a9\u5361\u6216\u672c\u6e38\u620f\u8d5e\u52a9\u5361\u3002"
            : L"Unit Editor accepts either a shared sponsor key or a Diplomacy Trainer key.",
        RECT{28, 64, client.right - 28, 104},
        RGB(178, 199, 202),
        small_font,
        DT_LEFT | DT_WORDBREAK | DT_END_ELLIPSIS);

    DrawTextBox(dc,
        chinese ? L"\u673a\u5668\u7801" : L"Machine code",
        RECT{28, 106, 300, 126},
        RGB(132, 158, 163),
        small_font,
        DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    const RECT machine_code = SponsorMachineCodeRect();
    DrawRoundPanel(dc, machine_code, RGB(13, 18, 20), RGB(56, 68, 72));
    DrawTextBox(dc,
        sponsor_machine_code_.empty() ? L"-" : AsciiToWide(sponsor_machine_code_),
        RECT{machine_code.left + 10, machine_code.top, machine_code.right - 10, machine_code.bottom},
        RGB(238, 252, 248),
        mono_font,
        DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    const RECT copy = SponsorCopyButtonRect();
    DrawRoundPanel(dc, copy, RGB(31, 50, 66), RGB(88, 218, 225));
    DrawTextBox(dc,
        chinese ? L"\u590d\u5236" : L"Copy",
        copy,
        RGB(216, 246, 252),
        label_font,
        DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    DrawTextBox(dc,
        chinese ? L"\u8d5e\u52a9\u7801" : L"Sponsor key",
        RECT{28, 204, client.right - 28, 224},
        RGB(132, 158, 163),
        small_font,
        DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    const RECT input = SponsorKeyInputRect();
    DrawRoundPanel(dc,
        input,
        sponsor_key_focused_ ? RGB(30, 42, 45) : RGB(13, 18, 20),
        sponsor_key_focused_ ? RGB(222, 192, 108) : RGB(56, 68, 72));
    DrawTextBox(dc,
        sponsor_key_input_.empty()
            ? (chinese ? L"\u8f93\u5165\u8d5e\u52a9\u7801" : L"Enter sponsor key")
            : AsciiToWide(sponsor_key_input_),
        RECT{input.left + 10, input.top, input.right - 10, input.bottom},
        sponsor_key_input_.empty() ? RGB(115, 137, 142) : RGB(238, 252, 248),
        mono_font,
        DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    std::wstring sponsor_status = AsciiToWide(sponsor_message_);
    if (sponsor_active_) {
        const wchar_t* issuer_label = sponsor_issuer_ == "master"
            ? (chinese ? L"\u901a\u7528\u8d5e\u52a9\u5361" : L"Shared sponsor key")
            : (chinese ? L"\u672c\u6e38\u620f\u8d5e\u52a9\u5361" : L"Diplomacy Trainer key");
        sponsor_status = std::wstring(issuer_label) + L"\n" + sponsor_status;
    }
    DrawTextBox(dc,
        sponsor_status,
        RECT{28, 270, client.right - 230, 342},
        sponsor_active_ ? RGB(126, 240, 160) : RGB(238, 204, 128),
        small_font,
        DT_LEFT | DT_WORDBREAK | DT_END_ELLIPSIS);
    const RECT activate = SponsorActivateButtonRect();
    DrawRoundPanel(dc, activate, RGB(69, 59, 32), RGB(222, 192, 108));
    DrawTextBox(dc,
        sponsor_active_
            ? (chinese ? L"\u5df2\u89e3\u9501" : L"Unlocked")
            : (chinese ? L"\u9a8c\u8bc1\u5e76\u89e3\u9501" : L"Activate"),
        activate,
        RGB(255, 238, 184),
        label_font,
        DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    DeleteObject(mono_font);
    DeleteObject(small_font);
    DeleteObject(label_font);
    DeleteObject(title_font);
    EndPaint(hwnd, &ps);
}

void OverlayController::HandleSponsorUnlockMouseDown(int x, int y) {
    if (ContainsPoint(SponsorCopyButtonRect(), x, y)) {
        if (sponsor_machine_code_.empty() || OpenClipboard(sponsor_unlock_window_) == 0) {
            sponsor_message_ = "Unable to copy machine code";
        } else {
            EmptyClipboard();
            const std::wstring code = AsciiToWide(sponsor_machine_code_);
            const std::size_t bytes = (code.size() + 1) * sizeof(wchar_t);
            HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, bytes);
            if (memory == nullptr) {
                sponsor_message_ = "Unable to copy machine code";
            } else {
                void* target = GlobalLock(memory);
                if (target == nullptr) {
                    GlobalFree(memory);
                    sponsor_message_ = "Unable to copy machine code";
                } else {
                    std::memcpy(target, code.c_str(), bytes);
                    GlobalUnlock(memory);
                    if (SetClipboardData(CF_UNICODETEXT, memory) == nullptr) {
                        GlobalFree(memory);
                        sponsor_message_ = "Unable to copy machine code";
                    } else {
                        sponsor_message_ = "Machine code copied";
                    }
                }
            }
            CloseClipboard();
        }
        InvalidateRect(sponsor_unlock_window_, nullptr, FALSE);
        return;
    }
    if (ContainsPoint(SponsorKeyInputRect(), x, y)) {
        sponsor_key_focused_ = true;
        SetFocus(sponsor_unlock_window_);
        InvalidateRect(sponsor_unlock_window_, nullptr, FALSE);
        return;
    }
    if (ContainsPoint(SponsorActivateButtonRect(), x, y)) {
        ActivateSponsor();
        return;
    }
    sponsor_key_focused_ = false;
    InvalidateRect(sponsor_unlock_window_, nullptr, FALSE);
}

void OverlayController::HandleSponsorUnlockChar(WPARAM ch) {
    if (!sponsor_key_focused_) {
        return;
    }
    if (ch == VK_RETURN) {
        ActivateSponsor();
        return;
    }
    if (ch == VK_BACK) {
        if (!sponsor_key_input_.empty()) {
            sponsor_key_input_.pop_back();
        }
    } else if ((std::isalnum(static_cast<unsigned char>(ch)) != 0 || ch == '-' || ch == '_' || ch == '.')
        && sponsor_key_input_.size() < 4096) {
        sponsor_key_input_.push_back(static_cast<char>(ch));
    }
    InvalidateRect(sponsor_unlock_window_, nullptr, FALSE);
}

void OverlayController::RefreshSponsorState() {
    if (!action_handler_) {
        sponsor_active_ = false;
        sponsor_machine_code_.clear();
        sponsor_issuer_.clear();
        sponsor_message_ = "Sponsor activation is unavailable";
        return;
    }
    const auto result = action_handler_(OverlayActionRequest{"sponsor.status", {}, 0, false});
    if (!result.ok) {
        sponsor_active_ = false;
        sponsor_issuer_.clear();
        sponsor_message_ = "Sponsor activation is unavailable";
        return;
    }
    sponsor_active_ = ExtractJsonBool(result.message, "active", false);
    sponsor_machine_code_ = ExtractJsonString(result.message, "machineCode");
    sponsor_issuer_ = ExtractJsonString(result.message, "issuer");
    sponsor_message_ = ExtractJsonString(result.message, "message");
    if (sponsor_message_.empty()) {
        sponsor_message_ = sponsor_active_ ? "Sponsor access is active" : "Sponsor access is not unlocked";
    }
}

void OverlayController::ActivateSponsor() {
    if (!action_handler_) {
        sponsor_message_ = "Sponsor activation is unavailable";
    } else if (sponsor_key_input_.empty()) {
        sponsor_message_ = "Enter a sponsor key";
    } else {
        const auto result = action_handler_(OverlayActionRequest{"sponsor.activate", sponsor_key_input_, 0, false});
        sponsor_active_ = ExtractJsonBool(result.message, "active", false);
        sponsor_machine_code_ = ExtractJsonString(result.message, "machineCode");
        sponsor_issuer_ = ExtractJsonString(result.message, "issuer");
        sponsor_message_ = ExtractJsonString(result.message, "message");
        if (sponsor_message_.empty()) {
            sponsor_message_ = result.ok ? "Sponsor access is active" : "Sponsor activation failed";
        }
        if (sponsor_active_) {
            sponsor_key_input_.clear();
            last_message_ = "Sponsor access unlocked. Unit Editor opened.";
            CloseSponsorUnlockOnThread();
            OpenUnitEditorOnThread();
        }
    }
    if (sponsor_unlock_window_ != nullptr) {
        InvalidateRect(sponsor_unlock_window_, nullptr, FALSE);
    }
    if (window_ != nullptr) {
        InvalidateRect(window_, nullptr, FALSE);
    }
}

void OverlayController::OpenUnitEditorOnThread() {
    RefreshSponsorState();
    if (!sponsor_active_) {
        last_message_ = "Unit Editor requires sponsor access.";
        OpenSponsorUnlockOnThread();
        return;
    }
    if (unit_editor_window_ == nullptr && !CreateUnitEditorWindow()) {
        last_message_ = "Failed to create unit editor window.";
        return;
    }
    SetWindowTextW(unit_editor_window_, UnitEditorWindowTitle(language_chinese_.load()));
    RefreshUnitEditorState();
    ShowWindow(unit_editor_window_, SW_SHOW);
    SetForegroundWindow(unit_editor_window_);
    SetFocus(unit_editor_window_);
    InvalidateRect(unit_editor_window_, nullptr, TRUE);
}

void OverlayController::CloseUnitEditorOnThread() {
    if (unit_editor_window_ == nullptr) {
        return;
    }
    ShowWindow(unit_editor_window_, SW_HIDE);
    focused_unit_field_ = 0;
}

bool OverlayController::CreateUnitEditorWindow() {
    if (window_instance_ == nullptr) {
        window_instance_ = GetModuleHandleW(nullptr);
    }
    unit_editor_class_name_ = std::wstring(kWindowClassName) + L".UnitEditor." + std::to_wstring(GetCurrentProcessId()) + L"." + std::to_wstring(reinterpret_cast<std::uintptr_t>(this));

    WNDCLASSW klass{};
    klass.lpfnWndProc = OverlayController::WindowProc;
    klass.hInstance = window_instance_;
    klass.lpszClassName = unit_editor_class_name_.c_str();
    klass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    klass.hbrBackground = nullptr;
    if (RegisterClassW(&klass) == 0) {
        logger_.Warn(std::string("unit_editor_register_class_failed:") + std::to_string(GetLastError()));
        return false;
    }

    int x = 96;
    int y = 96;
    if (window_ != nullptr) {
        RECT overlay_rect{};
        if (GetWindowRect(window_, &overlay_rect)) {
            x = overlay_rect.right + 16;
            y = overlay_rect.top;
        }
    }
    unit_editor_window_ = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
        unit_editor_class_name_.c_str(),
        UnitEditorWindowTitle(language_chinese_.load()),
        WS_OVERLAPPEDWINDOW,
        x,
        y,
        kUnitEditorWidth,
        kUnitEditorHeight,
        nullptr,
        nullptr,
        window_instance_,
        this);
    if (unit_editor_window_ == nullptr) {
        logger_.Warn(std::string("unit_editor_create_window_failed:") + std::to_string(GetLastError()));
        UnregisterClassW(unit_editor_class_name_.c_str(), window_instance_);
        unit_editor_class_name_.clear();
        return false;
    }
    SetTimer(unit_editor_window_, kRefreshTimerId, 600, nullptr);
    logger_.Info("unit_editor_window_created");
    return true;
}

void OverlayController::DestroyUnitEditorWindow() {
    if (unit_editor_window_ != nullptr) {
        KillTimer(unit_editor_window_, kRefreshTimerId);
        DestroyWindow(unit_editor_window_);
        unit_editor_window_ = nullptr;
    }
    if (!unit_editor_class_name_.empty() && window_instance_ != nullptr) {
        UnregisterClassW(unit_editor_class_name_.c_str(), window_instance_);
        unit_editor_class_name_.clear();
    }
}

void OverlayController::RefreshUnitEditorState() {
    if (!action_handler_) {
        return;
    }
    const auto result = action_handler_(OverlayActionRequest{"unit.current", {}, 0, false});
    if (result.ok) {
        unit_editor_snapshot_ = result.message;
    }
}

void OverlayController::PaintUnitEditor(HWND hwnd) {
    PAINTSTRUCT ps{};
    HDC dc = BeginPaint(hwnd, &ps);
    RECT rect{};
    GetClientRect(hwnd, &rect);
    const int width = std::max(1, static_cast<int>(rect.right - rect.left));
    const int height = std::max(1, static_cast<int>(rect.bottom - rect.top));
    FillRectColor(dc, rect, RGB(10, 14, 16));
    SetBkMode(dc, TRANSPARENT);

    const bool chinese = language_chinese_.load();
    const int scale = UnitEditorScalePercent(width, height);
    const auto font_size = [scale](int base) {
        return std::max(1, MulDiv(base, scale, 100));
    };
    HFONT title_font = MakeFont(chinese ? L"Microsoft YaHei UI" : L"Bahnschrift SemiBold", font_size(28), FW_SEMIBOLD);
    HFONT label_font = MakeFont(L"Microsoft YaHei UI", font_size(18), FW_MEDIUM);
    HFONT small_font = MakeFont(L"Microsoft YaHei UI", font_size(15), FW_NORMAL);
    HFONT header_font = MakeFont(L"Microsoft YaHei UI", font_size(16), FW_MEDIUM);
    HFONT mono_font = MakeFont(L"Consolas", font_size(17), FW_NORMAL);
    const UnitEditorView view = ParseUnitEditorSnapshot(unit_editor_snapshot_);
    const int field_count = static_cast<int>(view.fields.size());
    const int scroll_offset = ClampUnitEditorScrollOffset(unit_editor_scroll_offset_, field_count, width, height);
    unit_editor_scroll_offset_ = scroll_offset;
    const int margin = ScaleUnitEditorMetric(24, width, height);
    const int title_top = ScaleUnitEditorMetric(20, width, height);
    const int title_height = ScaleUnitEditorMetric(38, width, height);
    const int summary_top = title_top + title_height + ScaleUnitEditorMetric(8, width, height);
    const int summary_height = ScaleUnitEditorMetric(28, width, height);
    const int header_top = UnitEditorRowsTop(width, height) - ScaleUnitEditorMetric(36, width, height);
    const int header_height = ScaleUnitEditorMetric(26, width, height);

    RECT outer{8, 8, width - 8, height - 8};
    DrawRoundPanel(dc, outer, RGB(17, 23, 26), RGB(74, 94, 100));
    FillRectColor(dc, RECT{outer.left + 1, outer.top + 1, outer.right - 1, outer.top + 5}, RGB(88, 218, 225));
    DrawTextBox(dc,
        chinese ? L"\u5f53\u524d\u5175\u79cd\u7f16\u8f91" : L"Current Unit Editor",
        RECT{margin, title_top, width - margin, title_top + title_height},
        RGB(238, 252, 248),
        title_font,
        DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    DrawTextBox(dc,
        UnitEditorSummary(view, chinese),
        RECT{margin, summary_top, width - margin, summary_top + summary_height},
        RGB(143, 166, 170),
        small_font,
        DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    const int apply_width = ScaleUnitEditorMetric(82, width, height);
    const int input_width = ScaleUnitEditorMetric(150, width, height);
    const int gap = ScaleUnitEditorMetric(12, width, height);
    const int right_edge = width - margin - ScaleUnitEditorMetric(10, width, height);
    const int apply_left = right_edge - apply_width;
    const int input_left = apply_left - gap - input_width;
    DrawTextBox(dc,
        chinese ? L"\u5b57\u6bb5" : L"Field",
        RECT{margin + ScaleUnitEditorMetric(10, width, height), header_top, input_left - gap, header_top + header_height},
        RGB(132, 158, 163),
        header_font,
        DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    DrawTextBox(dc,
        chinese ? L"\u503c" : L"Value",
        RECT{input_left, header_top, input_left + input_width, header_top + header_height},
        RGB(132, 158, 163),
        header_font,
        DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    DrawTextBox(dc,
        chinese ? L"\u64cd\u4f5c" : L"Action",
        RECT{apply_left, header_top, right_edge, header_top + header_height},
        RGB(132, 158, 163),
        header_font,
        DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    const RECT rows_viewport = UnitEditorRowsViewportRect(width, height);
    SaveDC(dc);
    IntersectClipRect(dc, rows_viewport.left, rows_viewport.top, rows_viewport.right, rows_viewport.bottom);
    for (int index = 0; index < field_count; ++index) {
        const UnitFieldView& field = view.fields[index];
        RECT row = UnitFieldRowRect(width, height, index, scroll_offset);
        if (!Intersects(row, rows_viewport)) {
            continue;
        }
        DrawRoundPanel(dc,
            row,
            field.editable ? RGB(18, 27, 30) : RGB(20, 22, 24),
            field.editable ? RGB(64, 94, 98) : RGB(54, 60, 62));
        DrawTextBox(dc,
            UnitFieldLabel(field, chinese),
            RECT{row.left + ScaleUnitEditorMetric(14, width, height), row.top, row.right - ScaleUnitEditorMetric(260, width, height), row.bottom},
            field.available ? RGB(231, 246, 242) : RGB(126, 138, 140),
            label_font,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        if (field.editable && focused_unit_field_ != field.id) {
            unit_field_inputs_[field.id] = field.value.empty() ? "0" : field.value;
        }
        if (!unit_field_inputs_.contains(field.id)) {
            unit_field_inputs_[field.id] = field.value.empty() ? "0" : field.value;
        }

        RECT input = UnitFieldInputRect(width, height, index, scroll_offset);
        DrawRoundPanel(dc,
            input,
            focused_unit_field_ == field.id ? RGB(30, 42, 45) : RGB(13, 18, 20),
            focused_unit_field_ == field.id ? RGB(88, 218, 225) : RGB(56, 68, 72));
        DrawTextBox(dc,
            field.editable ? unit_field_inputs_[field.id] : field.value,
            RECT{input.left + 6, input.top, input.right - 6, input.bottom},
            field.available ? RGB(238, 252, 248) : RGB(126, 138, 140),
            mono_font,
            DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

        RECT apply = UnitFieldApplyRect(width, height, index, scroll_offset);
        DrawRoundPanel(dc,
            apply,
            field.editable ? RGB(28, 54, 49) : RGB(35, 39, 41),
            field.editable ? RGB(106, 235, 151) : RGB(76, 86, 88));
        DrawTextBox(dc,
            chinese ? L"\u5199\u5165" : L"Apply",
            apply,
            field.editable ? RGB(208, 255, 223) : RGB(126, 138, 140),
            small_font,
            DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }
    RestoreDC(dc, -1);
    DrawUnitEditorScrollbar(dc, width, height, field_count, scroll_offset);

    DrawTextBox(dc,
        chinese ? L"\u9009\u4e2d\u5355\u4f4d\u540e\u81ea\u52a8\u5237\u65b0\uff1b\u53ef\u62d6\u62fd\u7a97\u53e3\u8fb9\u7f18\u6216\u6eda\u8f6e\u67e5\u770b\u5168\u90e8\u5b57\u6bb5" : L"Select a unit to refresh; resize this window or scroll to inspect every field.",
        RECT{margin, height - ScaleUnitEditorMetric(52, width, height), width - margin, height - ScaleUnitEditorMetric(20, width, height)},
        RGB(132, 158, 163),
        small_font,
        DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    DeleteObject(mono_font);
    DeleteObject(header_font);
    DeleteObject(small_font);
    DeleteObject(label_font);
    DeleteObject(title_font);
    EndPaint(hwnd, &ps);
}

void OverlayController::HandleUnitEditorMouseDown(int x, int y) {
    const UnitEditorView view = ParseUnitEditorSnapshot(unit_editor_snapshot_);
    RECT client{};
    GetClientRect(unit_editor_window_, &client);
    const int width = std::max(1, static_cast<int>(client.right - client.left));
    const int height = std::max(1, static_cast<int>(client.bottom - client.top));
    const int field_count = static_cast<int>(view.fields.size());
    const int scroll_offset = ClampUnitEditorScrollOffset(unit_editor_scroll_offset_, field_count, width, height);
    unit_editor_scroll_offset_ = scroll_offset;
    for (int index = 0; index < field_count; ++index) {
        const UnitFieldView& field = view.fields[index];
        if (!field.editable) {
            continue;
        }
        if (ContainsPoint(UnitFieldInputRect(width, height, index, scroll_offset), x, y)) {
            focused_unit_field_ = field.id;
            unit_field_inputs_[field.id] = field.value.empty() ? "0" : field.value;
            SetFocus(unit_editor_window_);
            InvalidateRect(unit_editor_window_, nullptr, FALSE);
            return;
        }
        if (ContainsPoint(UnitFieldApplyRect(width, height, index, scroll_offset), x, y)) {
            focused_unit_field_ = field.id;
            ApplyUnitField(field.id);
            InvalidateRect(unit_editor_window_, nullptr, FALSE);
            return;
        }
    }
    focused_unit_field_ = 0;
    InvalidateRect(unit_editor_window_, nullptr, FALSE);
}

void OverlayController::HandleUnitEditorMouseWheel(int delta) {
    const UnitEditorView view = ParseUnitEditorSnapshot(unit_editor_snapshot_);
    RECT client{};
    GetClientRect(unit_editor_window_, &client);
    const int width = std::max(1, static_cast<int>(client.right - client.left));
    const int height = std::max(1, static_cast<int>(client.bottom - client.top));
    const int field_count = static_cast<int>(view.fields.size());
    const int current = ClampUnitEditorScrollOffset(unit_editor_scroll_offset_, field_count, width, height);
    const int step = delta > 0 ? -UnitEditorRowHeight(width, height) : UnitEditorRowHeight(width, height);
    unit_editor_scroll_offset_ = ClampUnitEditorScrollOffset(current + step, field_count, width, height);
    InvalidateRect(unit_editor_window_, nullptr, FALSE);
}

void OverlayController::HandleUnitEditorKeyDown(WPARAM key) {
    if (focused_unit_field_ != 0) {
        return;
    }
    const UnitEditorView view = ParseUnitEditorSnapshot(unit_editor_snapshot_);
    RECT client{};
    GetClientRect(unit_editor_window_, &client);
    const int width = std::max(1, static_cast<int>(client.right - client.left));
    const int height = std::max(1, static_cast<int>(client.bottom - client.top));
    const int field_count = static_cast<int>(view.fields.size());
    const RECT viewport = UnitEditorRowsViewportRect(width, height);
    const int row_height = UnitEditorRowHeight(width, height);
    const int page = std::max(row_height, static_cast<int>(viewport.bottom - viewport.top) - row_height);
    const int current = ClampUnitEditorScrollOffset(unit_editor_scroll_offset_, field_count, width, height);
    if (key == VK_NEXT) {
        unit_editor_scroll_offset_ = ClampUnitEditorScrollOffset(current + page, field_count, width, height);
    } else if (key == VK_PRIOR) {
        unit_editor_scroll_offset_ = ClampUnitEditorScrollOffset(current - page, field_count, width, height);
    } else if (key == VK_HOME) {
        unit_editor_scroll_offset_ = 0;
    } else if (key == VK_END) {
        unit_editor_scroll_offset_ = ClampUnitEditorScrollOffset(UnitEditorRowsContentHeight(field_count, width, height), field_count, width, height);
    } else {
        return;
    }
    InvalidateRect(unit_editor_window_, nullptr, FALSE);
}

void OverlayController::HandleUnitEditorChar(WPARAM ch) {
    if (focused_unit_field_ == 0) {
        return;
    }
    std::string& text = unit_field_inputs_[focused_unit_field_];
    if (ch == VK_RETURN) {
        ApplyUnitField(focused_unit_field_);
    } else if (ch == VK_BACK) {
        if (!text.empty()) {
            text.pop_back();
        }
    } else if (ch == '.' && text.find('.') == std::string::npos && text.size() < 12) {
        if (text.empty()) {
            text.push_back('0');
        }
        text.push_back('.');
    } else if (ch == '-' && text.empty()) {
        text.push_back('-');
    } else if (std::isdigit(static_cast<unsigned char>(ch)) != 0 && text.size() < 12) {
        text.push_back(static_cast<char>(ch));
    }
    InvalidateRect(unit_editor_window_, nullptr, FALSE);
}

void OverlayController::ApplyUnitField(int field_id) {
    if (!action_handler_) {
        return;
    }
    try {
        const double value = ParseDoubleOrOne(unit_field_inputs_[field_id]);
        const auto result = action_handler_(OverlayActionRequest{"unit.set", std::to_string(field_id), value, false});
        last_message_ = result.ok ? result.message : ("Failed: " + result.message);
        RefreshUnitEditorState();
    } catch (...) {
        last_message_ = "Invalid unit field value.";
    }
}

std::string OverlayController::SnapshotText() const {
    std::lock_guard lock(mutex_);
    return snapshot_;
}

std::string OverlayController::HotkeySummary() const {
    std::lock_guard lock(mutex_);
    return hotkey_summary_;
}

}  // namespace diplomacy
