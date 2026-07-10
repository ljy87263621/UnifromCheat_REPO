#include <cassert>
#include <cstdint>
#include <cstring>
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
    assert(definition.find(R"("soul")") != std::string::npos);
    assert(definition.find(R"("crystal")") == std::string::npos);
    assert(definition.find(R"("coin")") != std::string::npos);
    assert(definition.find(R"("research_instant")") != std::string::npos);

    const std::string status = SendPipeRequest(controller.PipeName(), R"({"id":"3","command":"status","payload":{}})");
    assert(status.find(R"("phase":"resolver_ready")") != std::string::npos);

    const std::string overlay_status = SendPipeRequest(controller.PipeName(), R"({"id":"overlay-status","command":"overlay.status","payload":{}})");
    assert(overlay_status.find(R"("ok":true)") != std::string::npos);
    assert(overlay_status.find(R"("hotkey":"F10")") != std::string::npos);
    assert(overlay_status.find(R"("mode":"interactive")") != std::string::npos);
    assert(overlay_status.find("Resources:") != std::string::npos);
    assert(overlay_status.find("Overlay accepts resource value input") != std::string::npos);

    const std::string overlay_toggle = SendPipeRequest(controller.PipeName(), R"({"id":"overlay-toggle","command":"overlay.toggle","payload":{}})");
    assert(overlay_toggle.find(R"("ok":true)") != std::string::npos);
    assert(overlay_toggle.find(R"("mode":"interactive")") != std::string::npos);

    const std::string overlay_hide = SendPipeRequest(controller.PipeName(), R"({"id":"overlay-hide","command":"overlay.hide","payload":{}})");
    assert(overlay_hide.find(R"("ok":true)") != std::string::npos);
    assert(overlay_hide.find(R"("mode":"interactive")") != std::string::npos);

    const std::string resolve = SendPipeRequest(controller.PipeName(), R"({"id":"resolve-1","command":"resolve","payload":{"features":["init"]}})");
    assert(resolve.find(R"("code":"module_not_loaded")") != std::string::npos);

    const std::string unresolved_resource = SendPipeRequest(controller.PipeName(), R"({"id":"resource-missing","command":"resource.read","payload":{"name":"wood"}})");
    assert(unresolved_resource.find(R"("code":"resource_state_unresolved")") != std::string::npos);

    int wood = 3773;
    const auto wood_address = reinterpret_cast<std::uintptr_t>(&wood);
    controller.InjectCapturedSlotForTest("wood", "rax", wood_address - 0x244);
    controller.InjectCapturedSlotForTest("wood", "rdx", 0x200);

    const std::string resource = SendPipeRequest(controller.PipeName(), R"({"id":"resource-read","command":"resource.read","payload":{"name":"wood"}})");
    assert(resource.find(R"("ok":true)") != std::string::npos);
    assert(resource.find(R"("name":"wood")") != std::string::npos);
    assert(resource.find(R"("value":3773)") != std::string::npos);

    const std::string written_resource = SendPipeRequest(controller.PipeName(), R"({"id":"resource-write","command":"resource.write","payload":{"name":"wood","value":4096}})");
    assert(written_resource.find(R"("ok":true)") != std::string::npos);
    assert(written_resource.find(R"("name":"wood")") != std::string::npos);
    assert(written_resource.find(R"("value":4096)") != std::string::npos);
    assert(wood == 4096);

    int resources[7] = {579, 1900, wood, 3583, 3107, 503, 91};
    const auto stone_address = reinterpret_cast<std::uintptr_t>(&resources[3]);
    const auto iron_address = reinterpret_cast<std::uintptr_t>(&resources[4]);
    controller.InjectCapturedSlotForTest("stone", "rdx", stone_address - 0x344);
    controller.InjectCapturedSlotForTest("stone", "rax", 0x300);
    controller.InjectCapturedSlotForTest("iron", "r10", iron_address - 0x444);
    controller.InjectCapturedSlotForTest("iron", "rdx", 0x400);

    const std::string soul_read = SendPipeRequest(controller.PipeName(), R"({"id":"soul-read","command":"resource.read","payload":{"name":"soul"}})");
    assert(soul_read.find(R"("ok":true)") != std::string::npos);
    assert(soul_read.find(R"("name":"soul")") != std::string::npos);
    assert(soul_read.find(R"("value":91)") != std::string::npos);

    const std::string coin_write = SendPipeRequest(controller.PipeName(), R"({"id":"coin-write","command":"resource.write","payload":{"name":"coin","value":777}})");
    assert(coin_write.find(R"("ok":true)") != std::string::npos);
    assert(coin_write.find(R"("name":"coin")") != std::string::npos);
    assert(coin_write.find(R"("value":777)") != std::string::npos);
    assert(coin_write.find(R"("retained":true)") != std::string::npos);
    assert(resources[5] == 777);

    auto* page = static_cast<std::uint8_t*>(VirtualAlloc(nullptr, 4096, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    assert(page != nullptr);
    std::memcpy(page, "\x44\x8B\x6C\x10\x44\x90\x90\x90", 8);
    controller.InjectResolvedFeatureForTest("wood", reinterpret_cast<std::uintptr_t>(page));
    controller.InjectHookCaveForTest("wood", reinterpret_cast<std::uintptr_t>(page + 128));

    const std::string enabled = SendPipeRequest(controller.PipeName(), R"({"id":"4","command":"hook.set","payload":{"name":"wood","enabled":true}})");
    assert(enabled.find(R"("ok":true)") != std::string::npos);
    assert(enabled.find(R"("active":true)") != std::string::npos);
    assert(page[0] == 0xE9);

    const std::string active_status = SendPipeRequest(controller.PipeName(), R"({"id":"active-status","command":"status","payload":{}})");
    assert(active_status.find(R"("wood":true)") != std::string::npos);
    assert(active_status.find(R"("resourceStateReady":true)") != std::string::npos);

    auto* research_page = static_cast<std::uint8_t*>(VirtualAlloc(nullptr, 4096, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    assert(research_page != nullptr);
    std::memcpy(research_page, "\xF3\x41\x0F\x11\x06\x90\x90\x90", 8);
    controller.InjectResolvedFeatureForTest("research_instant", reinterpret_cast<std::uintptr_t>(research_page));
    controller.InjectHookCaveForTest("research_instant", reinterpret_cast<std::uintptr_t>(research_page + 256));

    const std::string enabled_research = SendPipeRequest(controller.PipeName(), R"({"id":"research-enabled","command":"hook.set","payload":{"name":"research_instant","enabled":true}})");
    assert(enabled_research.find(R"("ok":true)") != std::string::npos);
    assert(enabled_research.find(R"("name":"research_instant")") != std::string::npos);
    assert(enabled_research.find(R"("active":true)") != std::string::npos);
    assert(research_page[0] == 0xE9);

    const std::string research_status = SendPipeRequest(controller.PipeName(), R"({"id":"research-status","command":"status","payload":{}})");
    assert(research_status.find(R"("research_instant":true)") != std::string::npos);

    const std::string logs = SendPipeRequest(controller.PipeName(), R"({"id":"5","command":"logs.tail","payload":{"after":0}})");
    assert(logs.find("runtime_started") != std::string::npos);
    assert(logs.find("ipc_started") != std::string::npos);

    const std::string shutdown = SendPipeRequest(controller.PipeName(), R"({"id":"6","command":"shutdown","payload":{"restore":true}})");
    assert(shutdown.find(R"("restored":true)") != std::string::npos);
    assert(std::memcmp(page, "\x44\x8B\x6C\x10\x44", 5) == 0);
    assert(std::memcmp(research_page, "\xF3\x41\x0F\x11\x06", 5) == 0);
    VirtualFree(page, 0, MEM_RELEASE);
    VirtualFree(research_page, 0, MEM_RELEASE);

    Sleep(200);
    std::cout << "runtime smoke passed\n";
    return 0;
}
