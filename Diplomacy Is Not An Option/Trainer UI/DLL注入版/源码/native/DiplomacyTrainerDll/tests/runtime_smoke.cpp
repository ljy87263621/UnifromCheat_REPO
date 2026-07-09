#include <cassert>
#include <iostream>
#include <string>

#include <windows.h>

#include "diplomacy/runtime_controller.h"

namespace {

std::string SendPipeRequest(const std::wstring& pipe_name, const std::string& request) {
    HANDLE pipe = INVALID_HANDLE_VALUE;
    for (int attempt = 0; attempt < 50; ++attempt) {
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
    const BOOL write_ok = WriteFile(pipe, line.data(), static_cast<DWORD>(line.size()), &written, nullptr);
    assert(write_ok);

    char buffer[8192] = {};
    DWORD read = 0;
    const BOOL read_ok = ReadFile(pipe, buffer, static_cast<DWORD>(sizeof(buffer) - 1), &read, nullptr);
    assert(read_ok);
    CloseHandle(pipe);
    return std::string(buffer, read);
}

}  // namespace

int main() {
    diplomacy::RuntimeController controller;
    assert(controller.Start(nullptr, false));

    const std::string health = SendPipeRequest(controller.PipeName(), R"({"id":"1","command":"health","payload":{}})");
    assert(health.find(R"("ok":true)") != std::string::npos);
    assert(health.find(R"("runtime":"dll")") != std::string::npos);

    const std::string definition = SendPipeRequest(controller.PipeName(), R"({"id":"2","command":"definition","payload":{}})");
    assert(definition.find(R"("hooks")") != std::string::npos);
    assert(definition.find(R"("research_instant")") != std::string::npos);

    const std::string status = SendPipeRequest(controller.PipeName(), R"({"id":"3","command":"status","payload":{}})");
    assert(status.find(R"("phase":"resolver_ready")") != std::string::npos);

    const std::string resolve = SendPipeRequest(controller.PipeName(), R"({"id":"resolve-1","command":"resolve","payload":{"features":["init"]}})");
    assert(resolve.find(R"("code":"module_not_loaded")") != std::string::npos);

    const std::string blocked = SendPipeRequest(controller.PipeName(), R"({"id":"4","command":"hook.set","payload":{"name":"wood","enabled":true}})");
    assert(blocked.find(R"("code":"phase_gate_locked")") != std::string::npos);

    const std::string logs = SendPipeRequest(controller.PipeName(), R"({"id":"5","command":"logs.tail","payload":{"after":0}})");
    assert(logs.find("runtime_started") != std::string::npos);
    assert(logs.find("ipc_started") != std::string::npos);

    const std::string shutdown = SendPipeRequest(controller.PipeName(), R"({"id":"6","command":"shutdown","payload":{"restore":true}})");
    assert(shutdown.find(R"("restored":true)") != std::string::npos);

    Sleep(200);
    std::cout << "runtime smoke passed\n";
    return 0;
}
