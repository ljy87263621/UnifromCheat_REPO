#include "diplomacy/overlay_controller.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <map>
#include <optional>
#include <string_view>
#include <vector>

#include "diplomacy/json_util.h"

#include <windowsx.h>

namespace diplomacy {

namespace {

constexpr const wchar_t* kWindowClassName = L"DiplomacyTrainerOverlayWindow";
constexpr UINT_PTR kRefreshTimerId = 1;
constexpr int kHotkeyId = 100;
constexpr UINT kRefreshMessage = WM_APP + 9;
constexpr UINT kShowMessage = WM_APP + 10;
constexpr UINT kHideMessage = WM_APP + 11;
constexpr UINT kToggleMessage = WM_APP + 12;
constexpr int kOverlayWidth = 900;
constexpr int kOverlayHeight = 680;
constexpr int kCornerRadius = 8;
constexpr int kMinOverlayScalePercent = 80;
constexpr int kMaxOverlayScalePercent = 150;

struct NamedState {
    std::string name;
    bool active = false;
};

struct SnapshotView {
    std::string pid = "-";
    std::string pipe = "-";
    std::string module = "-";
    std::string resolved = "-";
    std::string resource_state = "-";
    std::string safety = "Overlay accepts resource value input; writes apply immediately.";
    std::vector<NamedState> hooks;
    std::vector<NamedState> resources;
    std::map<std::string, std::string> resource_values;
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
    const wchar_t* features_title;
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
        L"Resources",
        L"Name",
        L"Current",
        L"New value",
        L"Apply",
        L"Features",
        L"Instant Research ON",
        L"Instant Research OFF",
        L"Click to toggle",
        L"Log",
        L"No log entries yet",
        L"Exit Trainer",
        L"Native interactive overlay | click fields, type numbers, press Enter or Apply | mouse wheel or +/- scales",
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
        L"\u8d44\u6e90",
        L"\u540d\u79f0",
        L"\u5f53\u524d",
        L"\u76ee\u6807\u503c",
        L"\u5199\u5165",
        L"\u529f\u80fd",
        L"\u77ac\u95f4\u7814\u7a76 \u5f00",
        L"\u77ac\u95f4\u7814\u7a76 \u5173",
        L"\u70b9\u51fb\u5207\u6362",
        L"\u65e5\u5fd7",
        L"\u6682\u65e0\u65e5\u5fd7",
        L"\u9000\u51fa\u4fee\u6539\u5668",
        L"\u539f\u751f\u4ea4\u4e92\u60ac\u6d6e\u7a97 | \u70b9\u51fb\u8f93\u5165\u6570\u503c\uff0cEnter \u6216\u5199\u5165\u751f\u6548 | \u6eda\u8f6e\u6216 +/- \u7f29\u653e",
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
        } else if (StartsWith(line, "Resources:")) {
            view.resources = ParseNamedStates(line, "Resources:");
        } else if (StartsWith(line, "ResourceValues:")) {
            view.resource_values = ParseNamedValues(line, "ResourceValues:");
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
    return {"food", "wood", "stone", "iron", "soul", "coin"};
}

std::wstring AsciiToWide(std::string_view value) {
    return std::wstring(value.begin(), value.end());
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

RECT ResourceRowRect(int index) {
    const int top = 196 + index * 42;
    return RECT{42, top, 554, top + 34};
}

RECT ResourceInputRect(int index) {
    const RECT row = ResourceRowRect(index);
    return RECT{row.left + 272, row.top + 7, row.left + 392, row.bottom - 5};
}

RECT ResourceApplyRect(int index) {
    const RECT row = ResourceRowRect(index);
    return RECT{row.left + 406, row.top + 7, row.left + 496, row.bottom - 5};
}

RECT ResearchToggleRect() {
    return RECT{610, 204, 852, 238};
}

RECT LanguageToggleRect() {
    return RECT{694, 62, 862, 98};
}

RECT ExitButtonRect() {
    return RECT{738, 626, 876, 660};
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

std::optional<int> FindResourceIndexAtInput(int x, int y) {
    const auto resources = ResourceOrder();
    for (int index = 0; index < static_cast<int>(resources.size()); ++index) {
        if (ContainsPoint(ResourceInputRect(index), x, y)) {
            return index;
        }
    }
    return std::nullopt;
}

std::optional<int> FindResourceIndexAtApply(int x, int y) {
    const auto resources = ResourceOrder();
    for (int index = 0; index < static_cast<int>(resources.size()); ++index) {
        if (ContainsPoint(ResourceApplyRect(index), x, y)) {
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
        line += AsciiToWide(entry.message);
        DrawTextBox(dc, line, line_rect, entry.level == "error" ? RGB(255, 156, 142) : RGB(178, 199, 202), log_font, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        line_rect.top += line_height;
        line_rect.bottom += line_height;
    }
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
        + ",\"hotkey\":\"F10\",\"mode\":\"interactive\",\"language\":\""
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

    switch (message) {
        case kShowMessage:
            self->SetVisibleOnThread(true);
            return 0;
        case kHideMessage:
            self->SetVisibleOnThread(false);
            return 0;
        case kToggleMessage:
            self->SetVisibleOnThread(!IsWindowVisible(hwnd));
            return 0;
        case kRefreshMessage:
            if (self->action_handler_) {
                (void)self->action_handler_(OverlayActionRequest{"refresh", {}, 0, false});
            }
            return 0;
        case WM_HOTKEY:
            if (wparam == kHotkeyId) {
                self->SetVisibleOnThread(!IsWindowVisible(hwnd));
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
        SetLayeredWindowAttributes(window_, RGB(0, 0, 0), 236, LWA_ALPHA);
    }
    ResizeOverlayOnThread(overlay_scale_percent_.load());
    RegisterHotKey(window_, kHotkeyId, 0, VK_F10);
    SetTimer(window_, kRefreshTimerId, 500, nullptr);
    ShowWindow(window_, SW_HIDE);
    return true;
}

void OverlayController::DestroyOverlayWindow() {
    if (window_ != nullptr) {
        UnregisterHotKey(window_, kHotkeyId);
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
    FillRectColor(dc, rect, RGB(10, 13, 15));

    SetMapMode(dc, MM_ANISOTROPIC);
    SetWindowExtEx(dc, kOverlayWidth, kOverlayHeight, nullptr);
    SetViewportExtEx(dc, width, height, nullptr);
    SetViewportOrgEx(dc, 0, 0, nullptr);
    SetBkMode(dc, TRANSPARENT);
    HFONT title_font = MakeFont(L"Bahnschrift SemiBold", 25, FW_SEMIBOLD);
    HFONT section_font = MakeFont(L"Microsoft YaHei UI", 17, FW_SEMIBOLD);
    HFONT label_font = MakeFont(L"Microsoft YaHei UI", 13, FW_MEDIUM);
    HFONT small_font = MakeFont(L"Microsoft YaHei UI", 12, FW_NORMAL);
    HFONT mono_font = MakeFont(L"Consolas", 13, FW_NORMAL);

    const std::string snapshot = SnapshotText();
    const SnapshotView view = ParseSnapshot(snapshot);
    const bool chinese = language_chinese_.load();
    const UiText& text = Text(chinese);

    RECT outer{8, 8, kOverlayWidth - 8, kOverlayHeight - 8};
    DrawRoundPanel(dc, outer, RGB(17, 22, 24), RGB(69, 88, 92));
    FillRectColor(dc, RECT{outer.left + 1, outer.top + 1, outer.right - 1, outer.top + 4}, RGB(88, 218, 225));

    RECT title_rect{24, 20, 560, 52};
    DrawTextBox(dc, L"Diplomacy Trainer DLL", title_rect, RGB(238, 252, 248), title_font, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    RECT subtitle_rect{25, 50, 640, 74};
    DrawTextBox(dc, text.subtitle, subtitle_rect, RGB(132, 158, 163), small_font, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    DrawChip(dc, RECT{694, 22, 774, 58}, text.mode_label, text.mode_value, RGB(106, 235, 151), small_font, label_font);
    DrawChip(dc, RECT{782, 22, 862, 58}, text.hotkey_label, L"F10", RGB(86, 210, 220), small_font, label_font);
    DrawChip(dc, LanguageToggleRect(), text.language_label, text.language_value, RGB(222, 192, 108), small_font, label_font);

    DrawChip(dc, RECT{24, 90, 190, 132}, text.pid_label, AsciiToWide(view.pid), RGB(86, 210, 220), small_font, label_font);
    DrawChip(dc, RECT{200, 90, 376, 132}, text.module_label, view.module.find("loaded") != std::string::npos ? text.loaded : text.not_loaded, RGB(106, 235, 151), small_font, label_font);
    DrawChip(dc, RECT{386, 90, 562, 132}, text.resolved_label, AsciiToWide(view.resolved), RGB(222, 192, 108), small_font, label_font);
    DrawChip(dc, RECT{572, 90, 862, 132}, text.resource_label, view.resource_state.find("ready") != std::string::npos ? text.ready : text.waiting, RGB(176, 138, 236), small_font, label_font);

    RECT resource_box{24, 150, 572, 462};
    DrawRoundPanel(dc, resource_box, RGB(22, 28, 31), RGB(48, 62, 66));
    DrawSectionTitle(dc, text.resources_title, resource_box, section_font);
    RECT header_rect{42, 176, 554, 194};
    DrawTextBox(dc, text.name_header, RECT{header_rect.left, header_rect.top, header_rect.left + 80, header_rect.bottom}, RGB(132, 158, 163), small_font, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    DrawTextBox(dc, text.current_header, RECT{header_rect.left + 108, header_rect.top, header_rect.left + 202, header_rect.bottom}, RGB(132, 158, 163), small_font, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    DrawTextBox(dc, text.new_value_header, RECT{header_rect.left + 272, header_rect.top, header_rect.left + 392, header_rect.bottom}, RGB(132, 158, 163), small_font, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    const auto resource_order = ResourceOrder();
    for (int index = 0; index < static_cast<int>(resource_order.size()); ++index) {
        const std::string& name = resource_order[index];
        RECT row = ResourceRowRect(index);
        const bool ready = StateActive(view.resources, name);
        const auto value_it = view.resource_values.find(name);
        const std::string current_value = value_it == view.resource_values.end() ? "-" : value_it->second;
        if (focused_resource_ != name && !current_value.empty() && current_value != "-") {
            resource_inputs_[name] = current_value;
        }
        if (!resource_inputs_.contains(name)) {
            resource_inputs_[name] = current_value == "-" ? "0" : current_value;
        }

        DrawRoundPanel(dc, row, RGB(18, 24, 27), ready ? RGB(57, 86, 76) : RGB(48, 58, 60));
        RECT dot{row.left + 10, row.top + 12, row.left + 22, row.top + 24};
        DrawStateDot(dc, dot, ready);
        DrawTextBox(dc, ResourceLabel(name, chinese), RECT{row.left + 32, row.top, row.left + 104, row.bottom}, ready ? RGB(232, 245, 241) : RGB(164, 178, 178), label_font, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        DrawTextBox(dc, current_value, RECT{row.left + 118, row.top, row.left + 220, row.bottom}, ready ? RGB(126, 240, 160) : RGB(126, 138, 140), mono_font, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

        RECT input = ResourceInputRect(index);
        DrawRoundPanel(dc, input, focused_resource_ == name ? RGB(30, 42, 45) : RGB(14, 18, 20), focused_resource_ == name ? RGB(88, 218, 225) : RGB(56, 68, 72));
        DrawTextBox(dc, resource_inputs_[name], RECT{input.left + 8, input.top, input.right - 8, input.bottom}, RGB(238, 252, 248), mono_font, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

        RECT apply = ResourceApplyRect(index);
        DrawRoundPanel(dc, apply, ready ? RGB(28, 54, 49) : RGB(35, 39, 41), ready ? RGB(106, 235, 151) : RGB(76, 86, 88));
        DrawTextBox(dc, text.apply, apply, ready ? RGB(208, 255, 223) : RGB(126, 138, 140), label_font, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }

    RECT feature_box{588, 150, 876, 266};
    DrawRoundPanel(dc, feature_box, RGB(22, 28, 31), RGB(48, 62, 66));
    DrawSectionTitle(dc, text.features_title, feature_box, section_font);
    const bool research_active = StateActive(view.hooks, "research_instant");
    RECT research = ResearchToggleRect();
    DrawRoundPanel(dc, research, research_active ? RGB(38, 79, 59) : RGB(28, 34, 36), research_active ? RGB(106, 235, 151) : RGB(86, 105, 108));
    DrawTextBox(dc, research_active ? text.research_on : text.research_off, research, research_active ? RGB(218, 255, 230) : RGB(230, 241, 238), label_font, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    RECT feature_note{606, 242, 858, 260};
    DrawTextBox(dc, text.click_to_toggle, feature_note, RGB(132, 158, 163), small_font, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    DrawLogPanel(dc, logger_, RECT{588, 282, 876, 584}, section_font, mono_font, small_font, chinese);

    RECT message_rect{24, 596, 876, 618};
    const std::string message = last_message_.empty() ? view.safety : last_message_;
    DrawTextBox(dc, message, message_rect, RGB(145, 164, 168), small_font, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    RECT exit = ExitButtonRect();
    DrawRoundPanel(dc, exit, RGB(75, 35, 38), RGB(196, 92, 94));
    DrawTextBox(dc, text.exit_label, exit, RGB(255, 224, 222), label_font, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    RECT footer_rect{24, 636, exit.left - 14, 660};
    DrawTextBox(dc, text.footer,
        footer_rect,
        RGB(115, 137, 142),
        small_font,
        DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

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

    const std::string snapshot = SnapshotText();
    const SnapshotView view = ParseSnapshot(snapshot);
    const auto resources = ResourceOrder();

    if (ContainsPoint(ExitButtonRect(), x, y)) {
        focused_resource_.clear();
        if (action_handler_) {
            const auto result = action_handler_(OverlayActionRequest{"shutdown", {}, 0, false});
            last_message_ = result.ok ? result.message : ("Failed: " + result.message);
        }
        InvalidateRect(window_, nullptr, FALSE);
        return;
    }

    if (ContainsPoint(LanguageToggleRect(), x, y)) {
        const bool chinese = !language_chinese_.load();
        language_chinese_.store(chinese);
        logger_.Info(chinese ? "overlay_language:zh-CN" : "overlay_language:en-US");
        last_message_ = chinese ? "Language switched to Chinese." : "Language switched to English.";
        focused_resource_.clear();
        SetFocus(window_);
        InvalidateRect(window_, nullptr, FALSE);
        return;
    }

    if (const auto index = FindResourceIndexAtInput(x, y); index.has_value()) {
        focused_resource_ = resources[*index];
        const auto value_it = view.resource_values.find(focused_resource_);
        if (value_it != view.resource_values.end() && (resource_inputs_[focused_resource_].empty() || resource_inputs_[focused_resource_] == "-")) {
            resource_inputs_[focused_resource_] = value_it->second == "-" ? "0" : value_it->second;
        }
        last_message_ = "Editing " + focused_resource_ + ". Press Enter or Apply.";
        SetFocus(window_);
        InvalidateRect(window_, nullptr, FALSE);
        return;
    }

    if (const auto index = FindResourceIndexAtApply(x, y); index.has_value()) {
        focused_resource_ = resources[*index];
        ApplyResourceValue(focused_resource_);
        InvalidateRect(window_, nullptr, FALSE);
        return;
    }

    if (ContainsPoint(ResearchToggleRect(), x, y)) {
        const bool active = StateActive(view.hooks, "research_instant");
        if (action_handler_) {
            const auto result = action_handler_(OverlayActionRequest{"hook.toggle", "research_instant", 0, !active});
            last_message_ = result.ok ? result.message : ("Failed: " + result.message);
        }
        InvalidateRect(window_, nullptr, FALSE);
        return;
    }

    focused_resource_.clear();
    SetFocus(window_);
    InvalidateRect(window_, nullptr, FALSE);
}

void OverlayController::HandleMouseWheel(int delta) {
    if (delta == 0) {
        return;
    }
    const int current = ClampScalePercent(overlay_scale_percent_.load());
    const int step = delta > 0 ? 10 : -10;
    ResizeOverlayOnThread(current + step);
}

void OverlayController::HandleKeyDown(WPARAM key) {
    if (!focused_resource_.empty()) {
        return;
    }
    const int current = ClampScalePercent(overlay_scale_percent_.load());
    if (key == VK_ADD || key == VK_OEM_PLUS) {
        ResizeOverlayOnThread(current + 10);
    } else if (key == VK_SUBTRACT || key == VK_OEM_MINUS) {
        ResizeOverlayOnThread(current - 10);
    }
}

void OverlayController::HandleChar(WPARAM ch) {
    if (focused_resource_.empty()) {
        return;
    }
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
    InvalidateRect(window_, nullptr, FALSE);
}

void OverlayController::ApplyResourceValue(const std::string& name) {
    if (!action_handler_) {
        last_message_ = "Overlay action handler is not available.";
        return;
    }
    try {
        const int value = ParseIntegerOrZero(resource_inputs_[name]);
        const auto result = action_handler_(OverlayActionRequest{"resource.write", name, value, false});
        last_message_ = result.ok ? result.message : ("Failed: " + result.message);
    } catch (...) {
        last_message_ = "Invalid number for " + name + ".";
    }
}

std::string OverlayController::SnapshotText() const {
    std::lock_guard lock(mutex_);
    return snapshot_;
}

}  // namespace diplomacy
