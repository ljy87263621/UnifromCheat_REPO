#include <windows.h>
#include <tlhelp32.h>

#include <filesystem>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>

#include "diplomacy/generated/features.hpp"

namespace {

struct Options {
    DWORD pid = 0;
    std::wstring dll_path;
    DWORD timeout_ms = 5000;
    bool shutdown_after_health = false;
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
        } else {
            return std::nullopt;
        }
    }
    return options;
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
        return PrintError("invalid_arguments", "usage: DiplomacyTrainerInjector.exe [--pid <pid>] --dll <path> [--timeout-ms <ms>] [--shutdown-after-health]");
    }

    if (options->pid == 0) {
        auto pid = FindProcessByName(diplomacy::generated::kProcessName);
        if (!pid.has_value()) {
            return PrintError("process_not_found", "target game process is not running");
        }
        options->pid = *pid;
    }

    if (options->dll_path.empty() || !std::filesystem::exists(options->dll_path)) {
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
    }

    PrintOk(options->pid, pipe_name, health_ok, shutdown_ok);
    return 0;
}
