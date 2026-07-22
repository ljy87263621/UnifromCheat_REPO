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
    wchar_t temp[MAX_PATH] = {};
    if (GetTempPathW(static_cast<DWORD>(std::size(temp)), temp) != 0) {
        std::wstring settings_dir = std::wstring(temp)
            + L"DiplomacyTrainerRuntimeSmoke-"
            + std::to_wstring(GetCurrentProcessId());
        CreateDirectoryW(settings_dir.c_str(), nullptr);
        SetEnvironmentVariableW(L"DIPLOMACY_TRAINER_SETTINGS_DIR", settings_dir.c_str());
    }

    diplomacy::RuntimeController controller;
    assert(controller.Start(nullptr, false));

    const std::string health = SendPipeRequest(controller.PipeName(), R"({"id":"1","command":"health","payload":{}})");
    assert(health.find(R"("ok":true)") != std::string::npos);
    assert(health.find(R"("runtime":"dll")") != std::string::npos);
    assert(health.find(R"("bridgeAssembly":"DiplomacyTrainerManagedBridgeRuntimeV5")") != std::string::npos);

    const std::string definition = SendPipeRequest(controller.PipeName(), R"({"id":"2","command":"definition","payload":{}})");
    assert(definition.find(R"("hooks")") != std::string::npos);
    assert(definition.find(R"("soul")") != std::string::npos);
    assert(definition.find(R"("crystal")") == std::string::npos);
    assert(definition.find(R"("coin")") != std::string::npos);
    assert(definition.find(R"("research_instant")") != std::string::npos);
    assert(definition.find(R"("expansions")") != std::string::npos);
    assert(definition.find(R"("parameters")") != std::string::npos);
    assert(definition.find(R"("hotkeys")") != std::string::npos);
    assert(definition.find(R"("overlay.toggle")") != std::string::npos);
    assert(definition.find(R"("resource_gain_multiplier")") != std::string::npos);

    const std::string status = SendPipeRequest(controller.PipeName(), R"({"id":"3","command":"status","payload":{}})");
    assert(status.find(R"("phase":"resolver_ready")") != std::string::npos);
    assert(status.find(R"("featureParams")") != std::string::npos);
    assert(status.find(R"("hotkeys")") != std::string::npos);
    assert(status.find(R"("minimal_embedded_bridge")") != std::string::npos);

    const std::string hotkey_list = SendPipeRequest(controller.PipeName(), R"({"id":"hotkey-list","command":"hotkey.list","payload":{}})");
    assert(hotkey_list.find(R"("ok":true)") != std::string::npos);
    assert(hotkey_list.find(R"("overlay.toggle")") != std::string::npos);
    assert(hotkey_list.find(R"("binding":"F10")") != std::string::npos);

    const std::string hotkey_set = SendPipeRequest(controller.PipeName(), R"({"id":"hotkey-set","command":"hotkey.set","payload":{"id":"overlay.show","binding":"Ctrl+Alt+F9"}})");
    assert(hotkey_set.find(R"("ok":true)") != std::string::npos);
    assert(hotkey_set.find(R"("binding":"Ctrl+Alt+F9")") != std::string::npos);

    const std::string hotkey_conflict = SendPipeRequest(controller.PipeName(), R"({"id":"hotkey-conflict","command":"hotkey.set","payload":{"id":"overlay.hide","binding":"Ctrl+Alt+F9"}})");
    assert(hotkey_conflict.find(R"("ok":false)") != std::string::npos);
    assert(hotkey_conflict.find(R"("code":"hotkey_conflict")") != std::string::npos);

    const std::string hotkey_trigger = SendPipeRequest(controller.PipeName(), R"({"id":"hotkey-trigger","command":"hotkey.trigger","payload":{"id":"overlay.toggle"}})");
    assert(hotkey_trigger.find(R"("ok":true)") != std::string::npos);
    assert(hotkey_trigger.find(R"("triggered":true)") != std::string::npos);

    const std::string hotkey_clear = SendPipeRequest(controller.PipeName(), R"({"id":"hotkey-clear","command":"hotkey.clear","payload":{"id":"overlay.show"}})");
    assert(hotkey_clear.find(R"("ok":true)") != std::string::npos);
    assert(hotkey_clear.find(R"("binding":"")") != std::string::npos);

    const std::string params = SendPipeRequest(controller.PipeName(), R"({"id":"param-get","command":"feature.param.get","payload":{}})");
    assert(params.find(R"("ok":true)") != std::string::npos);
    assert(params.find(R"("resource_gain_multiplier")") != std::string::npos);
    assert(params.find(R"("control":"slider-input")") != std::string::npos);

    const std::string param_set = SendPipeRequest(controller.PipeName(), R"({"id":"param-set","command":"feature.param.set","payload":{"id":"resource_gain_multiplier","multiplier":5}})");
    assert(param_set.find(R"("ok":true)") != std::string::npos);
    assert(param_set.find(R"("value":5)") != std::string::npos);
    assert(param_set.find(R"("status":"runtime-ready")") != std::string::npos);
    assert(param_set.find(R"("reason":"applied")") != std::string::npos);
    assert(param_set.find(R"("runtimeReason":"managed bridge unavailable")") != std::string::npos);

    const std::string param_specific = SendPipeRequest(controller.PipeName(), R"({"id":"param-get-2","command":"feature.param.get","payload":{"id":"resource_gain_multiplier"}})");
    assert(param_specific.find(R"("ok":true)") != std::string::npos);
    assert(param_specific.find(R"("value":5)") != std::string::npos);

    const std::string param_unknown = SendPipeRequest(controller.PipeName(), R"({"id":"param-unknown","command":"feature.param.get","payload":{"id":"unknown_param"}})");
    assert(param_unknown.find(R"("ok":false)") != std::string::npos);
    assert(param_unknown.find(R"("code":"invalid_request")") != std::string::npos);

    const std::string param_missing_value = SendPipeRequest(controller.PipeName(), R"({"id":"param-missing-value","command":"feature.param.set","payload":{"id":"resource_gain_multiplier"}})");
    assert(param_missing_value.find(R"("ok":false)") != std::string::npos);
    assert(param_missing_value.find(R"("requires numeric payload.value or payload.multiplier")") != std::string::npos);

    const std::string param_bad = SendPipeRequest(controller.PipeName(), R"({"id":"param-bad","command":"feature.param.set","payload":{"id":"research_speed_multiplier","value":25}})");
    assert(param_bad.find(R"("ok":false)") != std::string::npos);
    assert(param_bad.find(R"("code":"write_rejected")") != std::string::npos);

    const std::string verify_all = SendPipeRequest(controller.PipeName(), R"({"id":"verify-all","command":"feature.verify","payload":{}})");
    assert(verify_all.find(R"("ok":true)") != std::string::npos);
    assert(verify_all.find(R"("instant_build")") != std::string::npos);
    assert(verify_all.find(R"("free_build_train")") != std::string::npos);

    const std::string verify = SendPipeRequest(controller.PipeName(), R"({"id":"verify","command":"feature.verify","payload":{"id":"research_speed_multiplier"}})");
    assert(verify.find(R"("ok":true)") != std::string::npos);
    assert(verify.find(R"("canEnable":true)") != std::string::npos);
    assert(verify.find("ResearchContainerSingleton.Container.ResearchSpeed") != std::string::npos);

    const std::string verify_unknown = SendPipeRequest(controller.PipeName(), R"({"id":"verify-unknown","command":"feature.verify","payload":{"id":"unknown_feature"}})");
    assert(verify_unknown.find(R"("ok":false)") != std::string::npos);
    assert(verify_unknown.find(R"("unknown feature")") != std::string::npos);

    const std::string feature_state_unknown = SendPipeRequest(controller.PipeName(), R"({"id":"feature-state-unknown","command":"feature.state","payload":{"id":"resource_gain_multiplier"}})");
    assert(feature_state_unknown.find(R"("ok":false)") != std::string::npos);
    assert(feature_state_unknown.find("managed semantic ECS features only") != std::string::npos);

    const std::string feature_set_missing = SendPipeRequest(controller.PipeName(), R"({"id":"feature-set-missing","command":"feature.set","payload":{"enabled":true}})");
    assert(feature_set_missing.find(R"("ok":false)") != std::string::npos);
    assert(feature_set_missing.find("requires payload.id") != std::string::npos);

    const std::string feature_set_locked = SendPipeRequest(controller.PipeName(), R"({"id":"feature-set-locked","command":"feature.set","payload":{"id":"resource_gain_multiplier","enabled":true}})");
    assert(feature_set_locked.find(R"("ok":false)") != std::string::npos);
    assert(feature_set_locked.find(R"("code":"phase_gate_locked")") != std::string::npos);

    const std::string feature_set_missing_enabled = SendPipeRequest(controller.PipeName(), R"({"id":"feature-set-missing-enabled","command":"feature.set","payload":{"id":"instant_build"}})");
    assert(feature_set_missing_enabled.find(R"("ok":false)") != std::string::npos);
    assert(feature_set_missing_enabled.find("requires boolean payload.enabled") != std::string::npos);

    const std::string feature_set_unavailable = SendPipeRequest(controller.PipeName(), R"({"id":"feature-set-unavailable","command":"feature.set","payload":{"id":"instant_build","enabled":true}})");
    assert(feature_set_unavailable.find(R"("ok":false)") != std::string::npos);
    assert(feature_set_unavailable.find(R"("code":"managed_feature_unavailable")") != std::string::npos);

    const std::string overlay_status = SendPipeRequest(controller.PipeName(), R"({"id":"overlay-status","command":"overlay.status","payload":{}})");
    assert(overlay_status.find(R"("ok":true)") != std::string::npos);
    assert(overlay_status.find(R"("hotkey":"F10")") != std::string::npos);
    assert(overlay_status.find(R"("mode":"interactive")") != std::string::npos);
    assert(overlay_status.find("Resources:") != std::string::npos);
    assert(overlay_status.find("Params:") != std::string::npos);
    assert(overlay_status.find("ManagedFeatures:") != std::string::npos);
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

    const std::string write_missing_name = SendPipeRequest(controller.PipeName(), R"({"id":"resource-write-missing-name","command":"resource.write","payload":{"value":1}})");
    assert(write_missing_name.find(R"("ok":false)") != std::string::npos);
    assert(write_missing_name.find(R"("code":"invalid_request")") != std::string::npos);
    assert(write_missing_name.find("requires payload.name") != std::string::npos);

    const std::string write_missing_value = SendPipeRequest(controller.PipeName(), R"({"id":"resource-write-missing-value","command":"resource.write","payload":{"name":"wood"}})");
    assert(write_missing_value.find(R"("ok":false)") != std::string::npos);
    assert(write_missing_value.find(R"("code":"invalid_request")") != std::string::npos);
    assert(write_missing_value.find("requires numeric payload.value") != std::string::npos);

    const std::string write_out_of_range = SendPipeRequest(controller.PipeName(), R"({"id":"resource-write-range","command":"resource.write","payload":{"name":"wood","value":2147483648}})");
    assert(write_out_of_range.find(R"("ok":false)") != std::string::npos);
    assert(write_out_of_range.find(R"("code":"write_rejected")") != std::string::npos);

    const std::string batch_missing_resources = SendPipeRequest(controller.PipeName(), R"({"id":"batch-missing","command":"resource.batchWrite","payload":{}})");
    assert(batch_missing_resources.find(R"("ok":false)") != std::string::npos);
    assert(batch_missing_resources.find("requires payload.resources object") != std::string::npos);

    const std::string batch_unknown = SendPipeRequest(controller.PipeName(), R"({"id":"batch-unknown","command":"resource.batchWrite","payload":{"resources":{"wood":1,"crystal":2}}})");
    assert(batch_unknown.find(R"("ok":false)") != std::string::npos);
    assert(batch_unknown.find("unknown resource") != std::string::npos);

    const std::string batch_out_of_range = SendPipeRequest(controller.PipeName(), R"({"id":"batch-range","command":"resource.batchWrite","payload":{"resources":{"wood":2147483648}}})");
    assert(batch_out_of_range.find(R"("ok":false)") != std::string::npos);
    assert(batch_out_of_range.find(R"("code":"write_rejected")") != std::string::npos);

    const std::string locked_feature = SendPipeRequest(controller.PipeName(), R"({"id":"locked-feature","command":"hook.set","payload":{"name":"free_build_train","enabled":true}})");
    assert(locked_feature.find(R"("ok":false)") != std::string::npos);
    assert(locked_feature.find(R"("code":"phase_gate_locked")") != std::string::npos);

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

    const std::string batch_write = SendPipeRequest(controller.PipeName(), R"({"id":"batch-write","command":"resource.batchWrite","payload":{"resources":{"wood":8192,"coin":999}}})");
    assert(batch_write.find(R"("ok":true)") != std::string::npos);
    assert(batch_write.find(R"("requested":2)") != std::string::npos);
    assert(batch_write.find(R"("applied":2)") != std::string::npos);
    assert(batch_write.find(R"("complete":true)") != std::string::npos);
    assert(batch_write.find(R"("resource.batchWrite")") == std::string::npos);
    assert(wood == 8192);
    assert(resources[5] == 999);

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
