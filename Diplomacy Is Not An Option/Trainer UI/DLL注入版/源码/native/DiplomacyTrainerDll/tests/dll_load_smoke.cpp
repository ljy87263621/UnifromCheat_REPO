#include <cassert>
#include <filesystem>
#include <iostream>
#include <string>

#include <windows.h>

#include "diplomacy/generated/features.hpp"

namespace {

std::wstring PipeName() {
    return std::wstring(diplomacy::generated::kPipePrefix) + std::to_wstring(GetCurrentProcessId());
}

std::string SendPipeRequest(const std::wstring& pipe_name, const std::string& request) {
    HANDLE pipe = INVALID_HANDLE_VALUE;
    for (int attempt = 0; attempt < 100; ++attempt) {
        pipe = CreateFileW(pipe_name.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        if (pipe != INVALID_HANDLE_VALUE) {
            break;
        }
        Sleep(20);
    }
    assert(pipe != INVALID_HANDLE_VALUE);

    DWORD mode = PIPE_READMODE_MESSAGE;
    SetNamedPipeHandleState(pipe, &mode, nullptr, nullptr);

    DWORD written = 0;
    const std::string line = request + "\n";
    assert(WriteFile(pipe, line.data(), static_cast<DWORD>(line.size()), &written, nullptr));

    char buffer[8192] = {};
    DWORD read = 0;
    assert(ReadFile(pipe, buffer, static_cast<DWORD>(sizeof(buffer) - 1), &read, nullptr));
    CloseHandle(pipe);
    return std::string(buffer, read);
}

}  // namespace

int main(int argc, char** argv) {
    assert(argc == 2);
    const std::filesystem::path dll_path = std::filesystem::absolute(argv[1]);
    HMODULE module = LoadLibraryW(dll_path.wstring().c_str());
    assert(module != nullptr);

    const std::wstring pipe_name = PipeName();
    const std::string health = SendPipeRequest(pipe_name, R"({"id":"load-1","command":"health","payload":{}})");
    assert(health.find(R"("runtime":"dll")") != std::string::npos);

    const std::string shutdown = SendPipeRequest(pipe_name, R"({"id":"load-2","command":"shutdown","payload":{"restore":true}})");
    assert(shutdown.find(R"("restored":true)") != std::string::npos);

    Sleep(300);
    std::cout << "dll load smoke passed\n";
    return 0;
}
