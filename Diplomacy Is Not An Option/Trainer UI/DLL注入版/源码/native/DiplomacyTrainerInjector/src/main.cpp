#include <windows.h>
#include <tlhelp32.h>

#include <cctype>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "diplomacy/generated/features.hpp"

namespace {

struct Options {
    DWORD pid = 0;
    std::wstring dll_path;
    DWORD timeout_ms = 5000;
    bool shutdown_after_health = false;
    bool verify_readonly = false;
    bool verify_resource_hooks = false;
    bool verify_write_features = false;
};

struct ReadonlyChecks {
    bool health = false;
    bool definition = false;
    bool resolve = false;
    bool status = false;
    bool logs = false;
    bool shutdown = false;
};

std::string JsonEscape(std::string_view value) {
    std::ostringstream out;
    for (const unsigned char ch : value) {
        if (ch == '\\') {
            out << "\\\\";
        } else if (ch == '"') {
            out << "\\\"";
        } else if (ch == '\n') {
            out << "\\n";
        } else if (ch == '\r') {
            out << "\\r";
        } else {
            out << ch;
        }
    }
    return out.str();
}

std::string JsonString(std::string_view value) {
    return "\"" + JsonEscape(value) + "\"";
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

void PrintOk(DWORD pid, const std::wstring& pipe_name, bool health_ok, bool shutdown_ok) {
    std::cout << "{\"ok\":true,\"pid\":" << pid
              << ",\"pipe\":" << JsonString(WideToUtf8(pipe_name))
              << ",\"healthOk\":" << (health_ok ? "true" : "false")
              << ",\"shutdownOk\":" << (shutdown_ok ? "true" : "false")
              << ",\"error\":null}\n";
}

std::string ChecksJson(const ReadonlyChecks& checks) {
    std::ostringstream out;
    out << "{\"health\":" << (checks.health ? "true" : "false")
        << ",\"definition\":" << (checks.definition ? "true" : "false")
        << ",\"resolve\":" << (checks.resolve ? "true" : "false")
        << ",\"status\":" << (checks.status ? "true" : "false")
        << ",\"logsTail\":" << (checks.logs ? "true" : "false")
        << ",\"shutdown\":" << (checks.shutdown ? "true" : "false")
        << '}';
    return out.str();
}

std::string ResponsesJson(const std::vector<std::pair<std::string, std::string>>& responses) {
    std::ostringstream out;
    out << '[';
    for (std::size_t index = 0; index < responses.size(); ++index) {
        if (index != 0) {
            out << ',';
        }
        out << "{\"command\":" << JsonString(responses[index].first)
            << ",\"raw\":" << JsonString(responses[index].second)
            << '}';
    }
    out << ']';
    return out.str();
}

std::string StringArrayJson(const std::vector<std::string>& values) {
    std::ostringstream out;
    out << '[';
    for (std::size_t index = 0; index < values.size(); ++index) {
        if (index != 0) {
            out << ',';
        }
        out << JsonString(values[index]);
    }
    out << ']';
    return out.str();
}

void PrintReadonlyResult(
    DWORD pid,
    const std::wstring& pipe_name,
    const ReadonlyChecks& checks,
    const std::vector<std::pair<std::string, std::string>>& responses,
    std::string_view error_code,
    std::string_view error_message) {
    const bool ok = error_code.empty();
    std::cout << "{\"ok\":" << (ok ? "true" : "false")
              << ",\"pid\":" << pid
              << ",\"pipe\":" << JsonString(WideToUtf8(pipe_name))
              << ",\"phase\":\"readonly_live\""
              << ",\"verifiedCommands\":[\"health\",\"definition\",\"resolve\",\"status\",\"logs.tail\",\"shutdown\"]"
              << ",\"requiredResolved\":[\"wood\",\"stone\",\"iron\",\"init\",\"research_instant\"]"
              << ",\"checks\":" << ChecksJson(checks)
              << ",\"responses\":" << ResponsesJson(responses);
    if (ok) {
        std::cout << ",\"error\":null}\n";
    } else {
        std::cout << ",\"error\":{\"code\":" << JsonString(error_code)
                  << ",\"message\":" << JsonString(error_message) << "}}\n";
    }
}

int PrintError(std::string_view code, std::string_view message) {
    std::cout << "{\"ok\":false,\"pid\":null,\"pipe\":null,\"error\":{\"code\":"
              << JsonString(code) << ",\"message\":" << JsonString(message) << "}}\n";
    return 1;
}

std::optional<DWORD> ParseDword(const wchar_t* value) {
    wchar_t* end = nullptr;
    const unsigned long parsed = wcstoul(value, &end, 10);
    if (end == value || *end != L'\0' || parsed == 0) {
        return std::nullopt;
    }
    return static_cast<DWORD>(parsed);
}

std::optional<Options> ParseOptions(int argc, wchar_t** argv) {
    Options options;
    for (int index = 1; index < argc; ++index) {
        const std::wstring arg = argv[index];
        if (arg == L"--pid" && index + 1 < argc) {
            auto parsed = ParseDword(argv[++index]);
            if (!parsed.has_value()) {
                return std::nullopt;
            }
            options.pid = *parsed;
        } else if (arg == L"--dll" && index + 1 < argc) {
            options.dll_path = argv[++index];
        } else if (arg == L"--timeout-ms" && index + 1 < argc) {
            auto parsed = ParseDword(argv[++index]);
            if (!parsed.has_value()) {
                return std::nullopt;
            }
            options.timeout_ms = *parsed;
        } else if (arg == L"--shutdown-after-health") {
            options.shutdown_after_health = true;
        } else if (arg == L"--verify-readonly") {
            options.verify_readonly = true;
        } else if (arg == L"--verify-resource-hooks") {
            options.verify_resource_hooks = true;
        } else if (arg == L"--verify-write-features") {
            options.verify_write_features = true;
        } else {
            return std::nullopt;
        }
    }
    return options;
}

std::filesystem::path ExecutableDirectory() {
    std::wstring buffer(MAX_PATH, L'\0');
    DWORD size = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
    while (size == buffer.size()) {
        buffer.resize(buffer.size() * 2);
        size = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
    }
    buffer.resize(size);
    return std::filesystem::path(buffer).parent_path();
}

std::wstring ProcessName(DWORD pid) {
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) {
        return {};
    }
    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    std::wstring result;
    if (Process32FirstW(snapshot, &entry)) {
        do {
            if (entry.th32ProcessID == pid) {
                result = entry.szExeFile;
                break;
            }
        } while (Process32NextW(snapshot, &entry));
    }
    CloseHandle(snapshot);
    return result;
}

std::optional<DWORD> FindProcessByName(std::wstring_view name) {
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) {
        return std::nullopt;
    }
    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    std::optional<DWORD> result;
    if (Process32FirstW(snapshot, &entry)) {
        do {
            if (_wcsicmp(entry.szExeFile, std::wstring(name).c_str()) == 0) {
                result = entry.th32ProcessID;
                break;
            }
        } while (Process32NextW(snapshot, &entry));
    }
    CloseHandle(snapshot);
    return result;
}

bool IsProcessX64(HANDLE process) {
#if defined(_WIN64)
    using IsWow64Process2Fn = BOOL(WINAPI*)(HANDLE, USHORT*, USHORT*);
    auto* fn = reinterpret_cast<IsWow64Process2Fn>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "IsWow64Process2"));
    if (fn != nullptr) {
        USHORT process_machine = IMAGE_FILE_MACHINE_UNKNOWN;
        USHORT native_machine = IMAGE_FILE_MACHINE_UNKNOWN;
        if (fn(process, &process_machine, &native_machine)) {
            return process_machine == IMAGE_FILE_MACHINE_UNKNOWN && native_machine == IMAGE_FILE_MACHINE_AMD64;
        }
    }
    BOOL wow64 = FALSE;
    if (IsWow64Process(process, &wow64)) {
        return !wow64;
    }
    return false;
#else
    (void)process;
    return false;
#endif
}

std::wstring PipeName(DWORD pid) {
    return std::wstring(diplomacy::generated::kPipePrefix) + std::to_wstring(pid);
}

bool WaitForPipe(const std::wstring& pipe_name, DWORD timeout_ms) {
    const DWORD start = GetTickCount();
    while (GetTickCount() - start < timeout_ms) {
        if (WaitNamedPipeW(pipe_name.c_str(), 100)) {
            return true;
        }
    }
    return false;
}

std::optional<std::string> SendPipeRequest(const std::wstring& pipe_name, const std::string& request) {
    HANDLE pipe = INVALID_HANDLE_VALUE;
    for (int attempt = 0; attempt < 50; ++attempt) {
        pipe = CreateFileW(pipe_name.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        if (pipe != INVALID_HANDLE_VALUE) {
            break;
        }
        Sleep(20);
    }
    if (pipe == INVALID_HANDLE_VALUE) {
        return std::nullopt;
    }

    DWORD mode = PIPE_READMODE_MESSAGE;
    SetNamedPipeHandleState(pipe, &mode, nullptr, nullptr);

    DWORD written = 0;
    const std::string line = request + "\n";
    if (!WriteFile(pipe, line.data(), static_cast<DWORD>(line.size()), &written, nullptr)) {
        CloseHandle(pipe);
        return std::nullopt;
    }

    char buffer[8192] = {};
    DWORD read = 0;
    if (!ReadFile(pipe, buffer, static_cast<DWORD>(sizeof(buffer) - 1), &read, nullptr)) {
        CloseHandle(pipe);
        return std::nullopt;
    }
    CloseHandle(pipe);
    return std::string(buffer, read);
}

std::optional<std::string> SendStartupRequest(const std::wstring& pipe_name, const std::string& request) {
    for (int attempt = 0; attempt < 20; ++attempt) {
        auto response = SendPipeRequest(pipe_name, request);
        if (response.has_value()) {
            return response;
        }
        Sleep(100);
    }
    return std::nullopt;
}

bool ResponseContainsAll(const std::string& response, const std::vector<std::string>& needles) {
    for (const auto& needle : needles) {
        if (response.find(needle) == std::string::npos) {
            return false;
        }
    }
    return true;
}

std::optional<std::int64_t> ExtractJsonIntField(const std::string& response, std::string_view key) {
    const std::string needle = "\"" + std::string(key) + "\":";
    std::size_t pos = response.find(needle);
    if (pos == std::string::npos) {
        return std::nullopt;
    }
    pos += needle.size();
    while (pos < response.size() && std::isspace(static_cast<unsigned char>(response[pos])) != 0) {
        ++pos;
    }
    bool negative = false;
    if (pos < response.size() && response[pos] == '-') {
        negative = true;
        ++pos;
    }
    if (pos == response.size() || std::isdigit(static_cast<unsigned char>(response[pos])) == 0) {
        return std::nullopt;
    }
    std::int64_t value = 0;
    while (pos < response.size() && std::isdigit(static_cast<unsigned char>(response[pos])) != 0) {
        value = value * 10 + (response[pos] - '0');
        ++pos;
    }
    return negative ? -value : value;
}

int RunReadonlyVerification(DWORD pid, const std::wstring& pipe_name) {
    ReadonlyChecks checks;
    std::vector<std::pair<std::string, std::string>> responses;

    auto send = [&](std::string command, const std::string& request) -> std::optional<std::string> {
        auto response = SendPipeRequest(pipe_name, request);
        responses.emplace_back(std::move(command), response.value_or(std::string{}));
        return response;
    };
    auto fail = [&](std::string_view code, std::string_view message) -> int {
        if (!checks.shutdown) {
            const auto shutdown = send("shutdown", R"({"id":"readonly-shutdown-after-error","command":"shutdown","payload":{"restore":true}})");
            checks.shutdown = shutdown.has_value()
                && shutdown->find(R"("ok":true)") != std::string::npos
                && shutdown->find(R"("restored":true)") != std::string::npos;
        }
        PrintReadonlyResult(pid, pipe_name, checks, responses, code, message);
        return 1;
    };

    const auto health = send("health", R"({"id":"readonly-health","command":"health","payload":{}})");
    if (!health.has_value() || !ResponseContainsAll(*health, {R"("ok":true)", R"("runtime":"dll")"})) {
        return fail("health_failed", "health command failed");
    }
    checks.health = true;

    const auto definition = send("definition", R"({"id":"readonly-definition","command":"definition","payload":{}})");
    if (!definition.has_value() || !ResponseContainsAll(*definition, {R"("ok":true)", R"("hooks")", R"("research_instant")"})) {
        return fail("definition_failed", "definition command failed");
    }
    checks.definition = true;

    const auto resolve = send("resolve", R"({"id":"readonly-resolve","command":"resolve","payload":{}})");
    if (!resolve.has_value() || !ResponseContainsAll(*resolve, {R"("ok":true)", R"("loaded":true)", R"("wood":{)", R"("stone":{)", R"("iron":{)", R"("init":{)", R"("research_instant":{)"})) {
        return fail("resolve_failed", "resolve command did not locate all required features");
    }
    checks.resolve = true;

    const auto status = send("status", R"({"id":"readonly-status","command":"status","payload":{}})");
    if (!status.has_value() || !ResponseContainsAll(*status, {R"("ok":true)", R"("loaded":true)", R"("resourceStateReady":false)"})) {
        return fail("status_failed", "status command did not report the resolved module state");
    }
    checks.status = true;

    const auto logs = send("logs.tail", R"({"id":"readonly-logs","command":"logs.tail","payload":{"after":0}})");
    if (!logs.has_value() || !ResponseContainsAll(*logs, {R"("ok":true)", "runtime_started", "resolve_completed"})) {
        return fail("logs_failed", "logs.tail command did not include expected read-only verification events");
    }
    checks.logs = true;

    const auto shutdown = send("shutdown", R"({"id":"readonly-shutdown","command":"shutdown","payload":{"restore":true}})");
    if (!shutdown.has_value() || !ResponseContainsAll(*shutdown, {R"("ok":true)", R"("restored":true)"})) {
        return fail("shutdown_failed", "shutdown command failed");
    }
    checks.shutdown = true;

    PrintReadonlyResult(pid, pipe_name, checks, responses, {}, {});
    return 0;
}

void PrintResourceHookResult(
    DWORD pid,
    const std::wstring& pipe_name,
    const std::vector<std::string>& hooks,
    const std::vector<std::string>& resources,
    const std::map<std::string, bool>& resource_results,
    const std::vector<std::pair<std::string, std::string>>& responses,
    bool shutdown_ok,
    std::string_view error_code,
    std::string_view error_message) {
    const bool ok = error_code.empty();
    std::cout << "{\"ok\":" << (ok ? "true" : "false")
              << ",\"pid\":" << pid
              << ",\"pipe\":" << JsonString(WideToUtf8(pipe_name))
              << ",\"phase\":\"resource_hooks_live\""
              << ",\"verifiedCommands\":[\"health\",\"resolve\",\"hook.set\",\"status\",\"resource.read\",\"shutdown\"]"
              << ",\"enabledHooks\":" << StringArrayJson(hooks)
              << ",\"resources\":" << StringArrayJson(resources)
              << ",\"resourceResults\":{";
    std::size_t index = 0;
    for (const auto& [name, success] : resource_results) {
        if (index++ != 0) {
            std::cout << ',';
        }
        std::cout << JsonString(name) << ':' << (success ? "true" : "false");
    }
    std::cout << "},\"shutdownOk\":" << (shutdown_ok ? "true" : "false")
              << ",\"responses\":" << ResponsesJson(responses);
    if (ok) {
        std::cout << ",\"error\":null}\n";
    } else {
        std::cout << ",\"error\":{\"code\":" << JsonString(error_code)
                  << ",\"message\":" << JsonString(error_message) << "}}\n";
    }
}

int RunResourceHookVerification(DWORD pid, const std::wstring& pipe_name, DWORD timeout_ms) {
    const std::vector<std::string> hooks{"init", "wood", "stone", "iron"};
    const std::vector<std::string> resources{"food", "wood", "stone", "iron", "soul", "coin"};
    std::map<std::string, bool> resource_results;
    for (const auto& resource : resources) {
        resource_results[resource] = false;
    }
    std::vector<std::pair<std::string, std::string>> responses;
    bool shutdown_ok = false;

    auto send = [&](std::string command, const std::string& request) -> std::optional<std::string> {
        auto response = SendPipeRequest(pipe_name, request);
        responses.emplace_back(std::move(command), response.value_or(std::string{}));
        return response;
    };
    auto fail = [&](std::string_view code, std::string_view message) -> int {
        const auto shutdown = send("shutdown", R"({"id":"phase6-shutdown-after-error","command":"shutdown","payload":{"restore":true}})");
        shutdown_ok = shutdown.has_value()
            && shutdown->find(R"("ok":true)") != std::string::npos
            && shutdown->find(R"("restored":true)") != std::string::npos;
        PrintResourceHookResult(pid, pipe_name, hooks, resources, resource_results, responses, shutdown_ok, code, message);
        return 1;
    };

    const auto health = send("health", R"({"id":"phase6-health","command":"health","payload":{}})");
    if (!health.has_value() || !ResponseContainsAll(*health, {R"("ok":true)", R"("runtime":"dll")"})) {
        return fail("health_failed", "health command failed");
    }

    const auto resolve = send("resolve", R"({"id":"phase6-resolve","command":"resolve","payload":{}})");
    if (!resolve.has_value() || !ResponseContainsAll(*resolve, {R"("ok":true)", R"("loaded":true)", R"("wood":{)", R"("stone":{)", R"("iron":{)", R"("init":{)"})) {
        return fail("resolve_failed", "resolve did not locate all Phase 6 hooks");
    }

    for (const auto& hook : hooks) {
        const std::string request = "{\"id\":\"phase6-enable-" + hook
            + "\",\"command\":\"hook.set\",\"payload\":{\"name\":\"" + hook + "\",\"enabled\":true}}";
        const auto enabled = send("hook.set", request);
        if (!enabled.has_value() || !ResponseContainsAll(*enabled, {R"("ok":true)", R"("active":true)"})) {
            return fail("hook_enable_failed", "failed to enable hook: " + hook);
        }
    }

    const auto status = send("status", R"({"id":"phase6-status","command":"status","payload":{}})");
    if (!status.has_value() || !ResponseContainsAll(*status, {R"("ok":true)", R"("init":true)", R"("wood":true)", R"("stone":true)", R"("iron":true)"})) {
        return fail("status_failed", "status did not report all Phase 6 hooks active");
    }

    const DWORD start = GetTickCount();
    while (GetTickCount() - start < timeout_ms) {
        bool all_read = true;
        for (const auto& resource : resources) {
            if (resource_results[resource]) {
                continue;
            }
            all_read = false;
            const std::string request = "{\"id\":\"phase6-read-" + resource
                + "\",\"command\":\"resource.read\",\"payload\":{\"name\":\"" + resource + "\"}}";
            const auto response = send("resource.read", request);
            if (response.has_value()
                && ResponseContainsAll(*response, {R"("ok":true)", "\"name\":\"" + resource + "\"", R"("value":)"})) {
                resource_results[resource] = true;
            }
        }
        if (all_read) {
            break;
        }
        bool now_all_read = true;
        for (const auto& [_, success] : resource_results) {
            now_all_read = now_all_read && success;
        }
        if (now_all_read) {
            break;
        }
        Sleep(500);
    }

    bool all_read = true;
    for (const auto& [_, success] : resource_results) {
        all_read = all_read && success;
    }
    if (!all_read) {
        return fail("resource_capture_timeout", "Timed out waiting for the game to execute all Phase 6 capture hooks");
    }

    const auto shutdown = send("shutdown", R"({"id":"phase6-shutdown","command":"shutdown","payload":{"restore":true}})");
    shutdown_ok = shutdown.has_value()
        && shutdown->find(R"("ok":true)") != std::string::npos
        && shutdown->find(R"("restored":true)") != std::string::npos
        && shutdown->find(R"("wood":false)") != std::string::npos;
    if (!shutdown_ok) {
        return fail("shutdown_failed", "shutdown command failed after Phase 6 hooks");
    }

    PrintResourceHookResult(pid, pipe_name, hooks, resources, resource_results, responses, shutdown_ok, {}, {});
    return 0;
}

void PrintWriteFeatureResult(
    DWORD pid,
    const std::wstring& pipe_name,
    bool resource_write_rejected,
    bool resource_write_confirmed,
    bool resource_value_preserved,
    std::optional<std::int64_t> resource_value,
    bool research_rejected,
    bool research_enabled,
    bool shutdown_ok,
    const std::vector<std::pair<std::string, std::string>>& responses,
    std::string_view error_code,
    std::string_view error_message) {
    const bool ok = error_code.empty();
    std::cout << "{\"ok\":" << (ok ? "true" : "false")
              << ",\"pid\":" << pid
              << ",\"pipe\":" << JsonString(WideToUtf8(pipe_name))
              << ",\"phase\":\"write_features_live\""
              << ",\"verifiedCommands\":[\"health\",\"resolve\",\"hook.set\",\"resource.read\",\"resource.write\",\"status\",\"shutdown\"]"
              << ",\"resourceWrite\":{\"resource\":\"wood\",\"withoutConfirmationAccepted\":"
              << (resource_write_confirmed ? "true" : "false")
              << ",\"valuePreserved\":" << (resource_value_preserved ? "true" : "false")
              << ",\"value\":";
    if (resource_value.has_value()) {
        std::cout << *resource_value;
    } else {
        std::cout << "null";
    }
    std::cout << "},\"researchInstant\":{\"enabledWithoutConfirmation\":"
              << (research_enabled ? "true" : "false")
              << "},\"shutdownOk\":" << (shutdown_ok ? "true" : "false")
              << ",\"responses\":" << ResponsesJson(responses);
    if (ok) {
        std::cout << ",\"error\":null}\n";
    } else {
        std::cout << ",\"error\":{\"code\":" << JsonString(error_code)
                  << ",\"message\":" << JsonString(error_message) << "}}\n";
    }
}

int RunWriteFeatureVerification(DWORD pid, const std::wstring& pipe_name, DWORD timeout_ms) {
    std::vector<std::pair<std::string, std::string>> responses;
    bool resource_write_rejected = false;
    bool resource_write_confirmed = false;
    bool resource_value_preserved = false;
    std::optional<std::int64_t> resource_value;
    bool research_rejected = false;
    bool research_enabled = false;
    bool shutdown_ok = false;

    auto send = [&](std::string command, const std::string& request) -> std::optional<std::string> {
        auto response = SendPipeRequest(pipe_name, request);
        responses.emplace_back(std::move(command), response.value_or(std::string{}));
        return response;
    };
    auto fail = [&](std::string_view code, std::string_view message) -> int {
        if (!shutdown_ok) {
            const auto shutdown = send("shutdown", R"({"id":"phase7-shutdown-after-error","command":"shutdown","payload":{"restore":true}})");
            shutdown_ok = shutdown.has_value()
                && shutdown->find(R"("ok":true)") != std::string::npos
                && shutdown->find(R"("restored":true)") != std::string::npos;
        }
        PrintWriteFeatureResult(
            pid,
            pipe_name,
            resource_write_rejected,
            resource_write_confirmed,
            resource_value_preserved,
            resource_value,
            research_rejected,
            research_enabled,
            shutdown_ok,
            responses,
            code,
            message);
        return 1;
    };

    const auto health = send("health", R"({"id":"phase7-health","command":"health","payload":{}})");
    if (!health.has_value() || !ResponseContainsAll(*health, {R"("ok":true)", R"("runtime":"dll")"})) {
        return fail("health_failed", "health command failed");
    }

    const auto resolve = send("resolve", R"({"id":"phase7-resolve","command":"resolve","payload":{}})");
    if (!resolve.has_value() || !ResponseContainsAll(*resolve, {R"("ok":true)", R"("loaded":true)", R"("wood":{)", R"("research_instant":{)"})) {
        return fail("resolve_failed", "resolve did not locate Phase 7 targets");
    }

    const auto wood_hook = send("hook.set", R"({"id":"phase7-enable-wood","command":"hook.set","payload":{"name":"wood","enabled":true}})");
    if (!wood_hook.has_value() || !ResponseContainsAll(*wood_hook, {R"("ok":true)", R"("active":true)"})) {
        return fail("wood_hook_failed", "failed to enable wood capture hook");
    }

    const DWORD start = GetTickCount();
    while (GetTickCount() - start < timeout_ms) {
        const auto read = send("resource.read", R"({"id":"phase7-read-wood","command":"resource.read","payload":{"name":"wood"}})");
        if (read.has_value() && ResponseContainsAll(*read, {R"("ok":true)", R"("name":"wood")", R"("value":)"})) {
            resource_value = ExtractJsonIntField(*read, "value");
            if (resource_value.has_value()) {
                break;
            }
        }
        Sleep(500);
    }
    if (!resource_value.has_value()) {
        return fail("resource_capture_timeout", "Timed out waiting for the wood capture hook to provide a writable resource address");
    }

    const std::string value_text = std::to_string(*resource_value);
    const std::string confirmed_write_request =
        "{\"id\":\"phase7-write\",\"command\":\"resource.write\",\"payload\":{\"name\":\"wood\",\"value\":" + value_text + "}}";
    const auto confirmed_write = send("resource.write", confirmed_write_request);
    if (!confirmed_write.has_value()
        || !ResponseContainsAll(*confirmed_write, {R"("ok":true)", R"("name":"wood")", "\"value\":" + value_text})) {
        return fail("resource_write_failed", "confirmed resource.write did not succeed");
    }
    resource_write_confirmed = true;

    const auto reread = send("resource.read", R"({"id":"phase7-reread-wood","command":"resource.read","payload":{"name":"wood"}})");
    if (!reread.has_value() || ExtractJsonIntField(*reread, "value") != resource_value) {
        return fail("resource_write_verify_failed", "wood value changed after same-value resource.write verification");
    }
    resource_value_preserved = true;

    const auto enabled_research = send("hook.set", R"({"id":"phase7-research-enabled","command":"hook.set","payload":{"name":"research_instant","enabled":true}})");
    if (!enabled_research.has_value()
        || !ResponseContainsAll(*enabled_research, {R"("ok":true)", R"("name":"research_instant")", R"("active":true)"})) {
        return fail("research_enable_failed", "confirmed research_instant hook did not enable");
    }
    research_enabled = true;

    const auto status = send("status", R"({"id":"phase7-status","command":"status","payload":{}})");
    if (!status.has_value() || !ResponseContainsAll(*status, {R"("ok":true)", R"("wood":true)", R"("research_instant":true)"})) {
        return fail("status_failed", "status did not report Phase 7 hooks active");
    }

    const auto shutdown = send("shutdown", R"({"id":"phase7-shutdown","command":"shutdown","payload":{"restore":true}})");
    shutdown_ok = shutdown.has_value()
        && shutdown->find(R"("ok":true)") != std::string::npos
        && shutdown->find(R"("restored":true)") != std::string::npos
        && shutdown->find(R"("research_instant":false)") != std::string::npos;
    if (!shutdown_ok) {
        return fail("shutdown_failed", "shutdown command failed after Phase 7 verification");
    }

    PrintWriteFeatureResult(
        pid,
        pipe_name,
        resource_write_rejected,
        resource_write_confirmed,
        resource_value_preserved,
        resource_value,
        research_rejected,
        research_enabled,
        shutdown_ok,
        responses,
        {},
        {});
    return 0;
}

bool InjectDll(HANDLE process, const std::wstring& dll_path) {
    const auto bytes = static_cast<SIZE_T>((dll_path.size() + 1) * sizeof(wchar_t));
    void* remote_path = VirtualAllocEx(process, nullptr, bytes, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    if (remote_path == nullptr) {
        return false;
    }
    if (!WriteProcessMemory(process, remote_path, dll_path.c_str(), bytes, nullptr)) {
        VirtualFreeEx(process, remote_path, 0, MEM_RELEASE);
        return false;
    }
    auto* load_library = reinterpret_cast<LPTHREAD_START_ROUTINE>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "LoadLibraryW"));
    HANDLE thread = CreateRemoteThread(process, nullptr, 0, load_library, remote_path, 0, nullptr);
    if (thread == nullptr) {
        VirtualFreeEx(process, remote_path, 0, MEM_RELEASE);
        return false;
    }
    WaitForSingleObject(thread, 10000);
    DWORD exit_code = 0;
    GetExitCodeThread(thread, &exit_code);
    CloseHandle(thread);
    VirtualFreeEx(process, remote_path, 0, MEM_RELEASE);
    return exit_code != 0;
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
    auto options = ParseOptions(argc, argv);
    if (!options.has_value()) {
        return PrintError("invalid_arguments", "usage: DiplomacyTrainer.exe [--pid <pid>] [--dll <path>] [--timeout-ms <ms>] [--shutdown-after-health] [--verify-readonly] [--verify-resource-hooks] [--verify-write-features]");
    }

    if (options->pid == 0) {
        auto pid = FindProcessByName(diplomacy::generated::kProcessName);
        if (!pid.has_value()) {
            return PrintError("process_not_found", "target game process is not running");
        }
        options->pid = *pid;
    }

    if (options->dll_path.empty()) {
        options->dll_path = (ExecutableDirectory() / L"DiplomacyTrainer.dll").wstring();
    }

    if (!std::filesystem::exists(options->dll_path)) {
        return PrintError("dll_missing", "DLL path does not exist");
    }

    const std::wstring process_name = ProcessName(options->pid);
    if (process_name.empty()) {
        return PrintError("process_not_found", "target PID does not exist");
    }
    if (_wcsicmp(process_name.c_str(), diplomacy::generated::kProcessName) != 0) {
        return PrintError("process_name_mismatch", "target PID is not Diplomacy is Not an Option.exe");
    }

    HANDLE process = OpenProcess(
        PROCESS_CREATE_THREAD | PROCESS_QUERY_INFORMATION | PROCESS_VM_OPERATION | PROCESS_VM_WRITE | PROCESS_VM_READ,
        FALSE,
        options->pid);
    if (process == nullptr) {
        return PrintError("open_process_failed", "OpenProcess failed");
    }

    if (!IsProcessX64(process)) {
        CloseHandle(process);
        return PrintError("architecture_mismatch", "target process is not x64");
    }

    const std::filesystem::path absolute_dll = std::filesystem::absolute(options->dll_path);
    if (!InjectDll(process, absolute_dll.wstring())) {
        CloseHandle(process);
        return PrintError("injection_failed", "LoadLibraryW remote thread failed");
    }
    CloseHandle(process);

    const std::wstring pipe_name = PipeName(options->pid);
    if (!WaitForPipe(pipe_name, options->timeout_ms)) {
        return PrintError("pipe_timeout", "DLL was injected but IPC pipe did not become available before timeout");
    }

    bool health_ok = false;
    bool shutdown_ok = false;
    if (options->shutdown_after_health) {
        const auto health = SendPipeRequest(pipe_name, R"({"id":"injector-health","command":"health","payload":{}})");
        health_ok = health.has_value() && health->find(R"("ok":true)") != std::string::npos && health->find(R"("runtime":"dll")") != std::string::npos;
        if (!health_ok) {
            return PrintError("health_failed", "DLL pipe is available but health command failed");
        }
        const auto shutdown = SendPipeRequest(pipe_name, R"({"id":"injector-shutdown","command":"shutdown","payload":{"restore":true}})");
        shutdown_ok = shutdown.has_value() && shutdown->find(R"("ok":true)") != std::string::npos && shutdown->find(R"("restored":true)") != std::string::npos;
        if (!shutdown_ok) {
            return PrintError("shutdown_failed", "DLL health succeeded but shutdown command failed");
        }
        PrintOk(options->pid, pipe_name, health_ok, shutdown_ok);
        return 0;
    }

    if (options->verify_readonly) {
        return RunReadonlyVerification(options->pid, pipe_name);
    }

    if (options->verify_resource_hooks) {
        return RunResourceHookVerification(options->pid, pipe_name, options->timeout_ms);
    }

    if (options->verify_write_features) {
        return RunWriteFeatureVerification(options->pid, pipe_name, options->timeout_ms);
    }

    const auto health = SendStartupRequest(pipe_name, R"({"id":"oneclick-health","command":"health","payload":{}})");
    health_ok = health.has_value() && health->find(R"("ok":true)") != std::string::npos && health->find(R"("runtime":"dll")") != std::string::npos;
    const auto resolve = SendStartupRequest(pipe_name, R"({"id":"oneclick-resolve","command":"resolve","payload":{}})");
    const bool resolve_ok = resolve.has_value()
        && (resolve->find(R"("ok":true)") != std::string::npos || resolve->find(R"("code":"module_not_loaded")") != std::string::npos);
    const auto overlay = SendStartupRequest(pipe_name, R"({"id":"oneclick-overlay-show","command":"overlay.show","payload":{}})");
    const bool overlay_ok = overlay.has_value() && overlay->find(R"("ok":true)") != std::string::npos;
    if (!health_ok || !resolve_ok || !overlay_ok) {
        return PrintError("one_click_start_failed", "injection succeeded but startup IPC commands failed");
    }

    PrintOk(options->pid, pipe_name, health_ok, shutdown_ok);
    return 0;
}
