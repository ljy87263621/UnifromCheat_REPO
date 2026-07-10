#include "diplomacy/runtime_controller.h"

#include <cstring>
#include <sstream>
#include <thread>
#include <vector>

#include "diplomacy/capture_hook_planner.h"
#include "diplomacy/feature_definition.h"
#include "diplomacy/generated/features.hpp"
#include "diplomacy/json_util.h"
#include "diplomacy/module_resolver.h"
#include "diplomacy/pattern_resolver.h"
#include "diplomacy/stub_builder.h"

namespace diplomacy {
namespace {

std::string WideToUtf8(const std::wstring& value) {
    if (value.empty()) {
        return {};
    }
    const int size = WideCharToMultiByte(CP_UTF8, 0, value.c_str(), static_cast<int>(value.size()), nullptr, 0, nullptr, nullptr);
    std::string result(static_cast<std::size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, value.c_str(), static_cast<int>(value.size()), result.data(), size, nullptr, nullptr);
    return result;
}

std::wstring Utf8AsciiToWide(std::string_view value) {
    std::wstring result;
    result.reserve(value.size());
    for (const char ch : value) {
        result.push_back(static_cast<wchar_t>(ch));
    }
    return result;
}

std::wstring BuildPipeName(DWORD pid) {
    return std::wstring(generated::kPipePrefix) + std::to_wstring(pid);
}

const generated::ResourceDefinition* FindResource(std::string_view name) {
    for (const auto& resource : generated::kResourceDefinitions) {
        if (name == resource.id) {
            return &resource;
        }
    }
    return nullptr;
}

const generated::FeatureSpec* FindFeature(std::string_view name) {
    for (const auto& feature : generated::kFeatureSpecs) {
        if (name == feature.name) {
            return &feature;
        }
    }
    return nullptr;
}

bool IsPhase6CaptureHook(std::string_view name) {
    return name == "init"
        || name == "wood"
        || name == "stone"
        || name == "iron";
}

bool IsPhase7ConfirmedHook(std::string_view name) {
    return name == "research_instant";
}

bool IsResourceStateBacked(const generated::ResourceDefinition& resource) {
    return std::string_view(resource.feature_name) == "resource_state";
}

bool ExtractJsonBool(std::string_view json, std::string_view key, bool fallback) {
    const std::string needle = "\"" + std::string(key) + "\"";
    const std::size_t key_pos = json.find(needle);
    if (key_pos == std::string_view::npos) {
        return fallback;
    }
    const std::size_t colon = json.find(':', key_pos + needle.size());
    if (colon == std::string_view::npos) {
        return fallback;
    }
    const std::size_t value = json.find_first_not_of(" \t\r\n", colon + 1);
    if (value == std::string_view::npos) {
        return fallback;
    }
    if (json.substr(value, 4) == "true") {
        return true;
    }
    if (json.substr(value, 5) == "false") {
        return false;
    }
    return fallback;
}

std::vector<std::string> CaptureRegisters(const generated::FeatureSpec& feature) {
    std::vector<std::string> registers;
    for (std::size_t index = 0; index < feature.capture_register_count; ++index) {
        registers.push_back(feature.capture_registers[index]);
    }
    return registers;
}

std::uint8_t* AllocateNear(std::uintptr_t target) {
    constexpr std::uintptr_t kGranularity = 0x10000;
    constexpr std::uintptr_t kMaxDistance = 0x70000000;
    const std::uintptr_t base = target & ~(kGranularity - 1);
    for (std::uintptr_t delta = 0; delta < kMaxDistance; delta += kGranularity) {
        for (const int sign : {1, -1}) {
            if (sign < 0 && delta > base) {
                continue;
            }
            const std::uintptr_t candidate = sign > 0 ? base + delta : base - delta;
            if (candidate == 0) {
                continue;
            }
            auto* memory = static_cast<std::uint8_t*>(VirtualAlloc(
                reinterpret_cast<void*>(candidate),
                0x1000,
                MEM_COMMIT | MEM_RESERVE,
                PAGE_EXECUTE_READWRITE));
            if (memory != nullptr) {
                return memory;
            }
        }
    }
    return nullptr;
}

}  // namespace

RuntimeController::RuntimeController()
    : overlay_(logger_, [this](const OverlayActionRequest& request) { return HandleOverlayAction(request); }),
      ipc_(logger_, [this](std::string_view line) { return HandleRequest(line); }) {}

RuntimeController::~RuntimeController() {
    Stop();
}

bool RuntimeController::Start(HMODULE module, bool self_unload) {
    if (started_.exchange(true)) {
        return true;
    }
    module_ = module;
    self_unload_ = self_unload;
    pid_ = GetCurrentProcessId();
    logger_.Info("runtime_starting");
    RefreshOverlaySnapshot();
    (void)overlay_.Start(module_);
    (void)ResolvePayload();
    EnableStartupCaptureHooks();
    const bool ok = ipc_.Start(BuildPipeName(pid_));
    if (ok) {
        logger_.Info("runtime_started");
        RefreshOverlaySnapshot();
    } else {
        logger_.Error("runtime_ipc_start_failed");
    }
    return ok;
}

void RuntimeController::Stop() {
    if (!started_.exchange(false)) {
        return;
    }
    logger_.Info("runtime_stopped");
    RestoreHooks();
    resource_state_.ShutdownManagedBridgeDispatcher();
    overlay_.Stop();
    ipc_.Stop();
}

std::string RuntimeController::HandleRequest(std::string_view line) {
    std::lock_guard lock(state_mutex_);
    const std::string id = ExtractJsonString(line, "id");
    const std::string command = ExtractJsonString(line, "command");
    if (id.empty() || command.empty()) {
        return ErrorResponse(id.empty() ? "unknown" : id, "invalid_request", "request must include id and command");
    }

    if (command == "health") {
        return OkResponse(id, HealthPayload());
    }
    if (command == "definition") {
        return OkResponse(id, BuildDefinitionJson());
    }
    if (command == "status") {
        RefreshOverlaySnapshot();
        return OkResponse(id, StatusPayload());
    }
    if (command == "overlay.status") {
        RefreshOverlaySnapshot();
        return OkResponse(id, overlay_.StatusJson());
    }
    if (command == "overlay.show") {
        RefreshOverlaySnapshot();
        overlay_.Show();
        return OkResponse(id, overlay_.StatusJson());
    }
    if (command == "overlay.hide") {
        overlay_.Hide();
        return OkResponse(id, overlay_.StatusJson());
    }
    if (command == "overlay.toggle") {
        RefreshOverlaySnapshot();
        overlay_.Toggle();
        return OkResponse(id, overlay_.StatusJson());
    }
    if (command == "logs.tail") {
        const auto after = static_cast<std::uint64_t>(ExtractJsonInt(line, "after", 0));
        return OkResponse(id, logger_.TailJson(after));
    }
    if (command == "resolve") {
        const std::string payload = ResolvePayload();
        EnableStartupCaptureHooks();
        RefreshOverlaySnapshot();
        if (!module_loaded_) {
            return ErrorResponse(id, "module_not_loaded", "lib_burst_generated.dll is not loaded in the current process");
        }
        return OkResponse(id, payload);
    }
    if (command == "hook.set") {
        const std::string name = ExtractJsonString(line, "name");
        const bool enabled = ExtractJsonBool(line, "enabled", false);
        if (!IsPhase6CaptureHook(name) && !IsPhase7ConfirmedHook(name)) {
            return ErrorResponse(id, "phase_gate_locked", "Only Phase 6 capture hooks and confirmed Phase 7 hooks are unlocked");
        }
        const std::string payload = SetHookActive(name, enabled);
        if (payload.empty()) {
            return ErrorResponse(id, "hook_unresolved", "Hook target or cave is not available");
        }
        RefreshOverlaySnapshot();
        return OkResponse(id, payload);
    }
    if (command == "resource.read") {
        const std::string payload = ResourceReadPayload(line);
        if (payload.empty()) {
            return ErrorResponse(id, "resource_state_unresolved", "Resource capture slots are not available yet");
        }
        RefreshOverlaySnapshot();
        return OkResponse(id, payload);
    }
    if (command == "resource.write") {
        const std::string payload = ResourceWritePayload(line);
        if (payload.empty()) {
            return ErrorResponse(id, "resource_state_unresolved", "Resource capture slots are not available yet");
        }
        RefreshOverlaySnapshot();
        return OkResponse(id, payload);
    }
    if (command == "debug.resource.probe") {
        const std::string payload = DebugResourcePayload(line, false);
        if (payload.empty()) {
            return ErrorResponse(id, "debug_probe_unavailable", "Managed resource debug probe is not available");
        }
        return OkResponse(id, payload);
    }
    if (command == "debug.resource.writeProbe") {
        const std::string payload = DebugResourcePayload(line, true);
        if (payload.empty()) {
            return ErrorResponse(id, "debug_probe_unavailable", "Managed resource debug write probe is not available");
        }
        return OkResponse(id, payload);
    }
    if (command == "shutdown") {
        logger_.Info("shutdown_command_accepted");
        RestoreHooks();
        overlay_.Hide();
        ScheduleShutdown();
        return OkResponse(id, "{\"restored\":true,\"active\":" + ActiveHookMapJson() + "}");
    }
    return ErrorResponse(id, "invalid_request", "unknown command: " + command);
}

const std::wstring& RuntimeController::PipeName() const {
    return ipc_.PipeName();
}

Logger& RuntimeController::GetLogger() {
    return logger_;
}

void RuntimeController::InjectCapturedSlotForTest(std::string feature_name, std::string slot_name, std::uintptr_t value) {
    std::lock_guard lock(state_mutex_);
    resource_state_.UpdateCapture(std::move(feature_name), std::move(slot_name), value);
}

void RuntimeController::InjectResolvedFeatureForTest(std::string feature_name, std::uintptr_t target_address) {
    std::lock_guard lock(state_mutex_);
    test_targets_[std::move(feature_name)] = target_address;
}

void RuntimeController::InjectHookCaveForTest(std::string feature_name, std::uintptr_t cave_address) {
    std::lock_guard lock(state_mutex_);
    test_caves_[std::move(feature_name)] = cave_address;
}

std::string RuntimeController::OkResponse(std::string_view id, std::string payload) const {
    return "{\"id\":" + JsonString(id) + ",\"ok\":true,\"payload\":" + std::move(payload) + ",\"error\":null}";
}

std::string RuntimeController::ErrorResponse(std::string_view id, std::string_view code, std::string_view message) const {
    return "{\"id\":" + JsonString(id) + ",\"ok\":false,\"payload\":null,\"error\":{\"code\":"
        + JsonString(code) + ",\"message\":" + JsonString(message) + "}}";
}

std::string RuntimeController::HealthPayload() const {
    std::ostringstream out;
    out << "{\"runtime\":\"dll\",\"pid\":" << pid_
        << ",\"version\":" << JsonString(generated::kRuntimeVersion)
        << ",\"pipe\":" << JsonString(WideToUtf8(PipeName()))
        << '}';
    return out.str();
}

std::string RuntimeController::StatusPayload() const {
    return "{\"loaded\":"
        + std::string(module_loaded_ ? "true" : "false")
        + ",\"module\":"
        + JsonString(generated::kModuleName)
        + ",\"moduleBase\":"
        + (module_loaded_ ? std::to_string(module_base_) : "null")
        + ",\"resolved\":"
        + ResolvedMapJson()
        + ",\"active\":"
        + ActiveHookMapJson()
        + ",\"resourceStateReady\":"
        + (resource_state_.HasAnyCapture() ? "true" : "false")
        + ",\"phase\":\"resolver_ready\"}";
}

std::string RuntimeController::ResolvePayload() {
    const auto module = FindLoadedModule(Utf8AsciiToWide(generated::kModuleName));
    resolved_.clear();
    module_loaded_ = module.has_value();
    if (!module_loaded_) {
        module_base_ = 0;
        return "{}";
    }

    module_base_ = reinterpret_cast<std::uintptr_t>(module->handle);
    for (const auto& feature : generated::kFeatureSpecs) {
        FeaturePatternSpec spec{
            feature.name,
            feature.signature,
            feature.original_hex,
            feature.anchor_offset,
            feature.overwrite_len,
            feature.allow_ambiguous,
            feature.has_candidate_index,
            feature.candidate_index,
            feature.rva_hint,
        };
        const auto result = PatternResolver::Resolve(module->text.base, module->text.size, module->text.rva, spec);
        if (result.ok) {
            resolved_[result.value.name] = result.value;
        } else {
            logger_.Warn(std::string("resolve_failed:") + feature.name);
        }
    }
    logger_.Info("resolve_completed");
    return "{\"loaded\":true,\"module\":" + JsonString(generated::kModuleName)
        + ",\"moduleBase\":" + std::to_string(module_base_)
        + ",\"resolved\":" + ResolvedMapJson()
        + "}";
}

std::string RuntimeController::ResolvedMapJson() const {
    std::ostringstream out;
    out << '{';
    std::size_t index = 0;
    for (const auto& [name, item] : resolved_) {
        if (index++ != 0) {
            out << ',';
        }
        out << JsonString(name)
            << ":{\"rva\":" << item.rva
            << ",\"matchCount\":" << item.match_count
            << ",\"ambiguous\":" << (item.ambiguous ? "true" : "false")
            << ",\"selectionMethod\":" << JsonString(item.selection_method)
            << '}';
    }
    out << '}';
    return out.str();
}

std::string RuntimeController::ActiveHookMapJson() const {
    std::ostringstream out;
    out << '{';
    for (std::size_t index = 0; index < generated::kHookDefinitions.size(); ++index) {
        if (index != 0) {
            out << ',';
        }
        const std::string name = generated::kHookDefinitions[index].id;
        out << JsonString(name) << ':' << (hook_manager_.IsActive(name) ? "true" : "false");
    }
    out << '}';
    return out.str();
}

std::string RuntimeController::OverlaySnapshotText() const {
    std::ostringstream out;
    out << "Diplomacy Trainer DLL - Phase 10 Overlay\n"
        << "F10: show/hide | Mode: interactive\n"
        << "PID: " << pid_ << "\n"
        << "Pipe: " << WideToUtf8(PipeName()) << "\n"
        << "Module: " << (module_loaded_ ? "loaded" : "not loaded") << " (" << generated::kModuleName << ")\n"
        << "Resolved: " << resolved_.size() << "/" << generated::kFeatureSpecs.size() << "\n"
        << "Hooks:";
    for (const auto& hook : generated::kHookDefinitions) {
        const std::string name = hook.id;
        out << " " << name << "=" << (hook_manager_.IsActive(name) ? "ON" : "off");
    }
    out << "\nResources:";
    for (const auto& resource : generated::kResourceDefinitions) {
        out << " " << resource.id << "="
            << (resource_state_.HasFeatureCapture(resource.feature_name) ? "ready" : "waiting");
    }
    out << "\nResourceValues:";
    for (const auto& resource : generated::kResourceDefinitions) {
        if (IsResourceStateBacked(resource) && !resource_state_.HasFeatureCapture(resource.feature_name)) {
            out << " " << resource.id << "=-";
            continue;
        }
        const auto value = resource_state_.Read(resource);
        out << " " << resource.id << "=" << (value.ok ? std::to_string(value.value) : "-");
    }
    out << "\nResourceState: " << (resource_state_.HasAnyCapture() ? "ready" : "waiting for capture hooks")
        << "\nOverlay accepts resource value input; writes apply immediately.";
    return out.str();
}

void RuntimeController::RefreshOverlaySnapshot() {
    overlay_.UpdateSnapshot(OverlaySnapshotText());
}

std::string RuntimeController::HookSetPayload(std::string_view line) {
    const std::string name = ExtractJsonString(line, "name");
    const bool enabled = ExtractJsonBool(line, "enabled", false);
    return SetHookActive(name, enabled);
}

std::string RuntimeController::SetHookActive(const std::string& name, bool enabled) {
    if (!enabled) {
        const auto disabled = hook_manager_.Disable(name);
        if (!disabled.ok) {
            return {};
        }
        return "{\"name\":" + JsonString(name) + ",\"active\":false}";
    }

    const auto* feature = FindFeature(name);
    if (feature == nullptr) {
        return {};
    }
    if (feature->kind != generated::FeatureKind::Capture && feature->kind != generated::FeatureKind::InstantResearch) {
        return {};
    }

    std::uintptr_t target_address = 0;
    const auto test_target = test_targets_.find(name);
    if (test_target != test_targets_.end()) {
        target_address = test_target->second;
    } else {
        const auto resolved = resolved_.find(name);
        if (!module_loaded_ || resolved == resolved_.end()) {
            return {};
        }
        target_address = module_base_ + resolved->second.rva;
    }

    std::uint8_t* cave = nullptr;
    const auto test_cave = test_caves_.find(name);
    if (test_cave != test_caves_.end()) {
        cave = reinterpret_cast<std::uint8_t*>(test_cave->second);
    } else {
        const auto owned = owned_caves_.find(name);
        cave = owned == owned_caves_.end() ? nullptr : owned->second;
        if (cave == nullptr) {
            cave = AllocateNear(target_address);
            if (cave == nullptr) {
                return {};
            }
            owned_caves_[name] = cave;
        }
    }

    const auto original = ParseHexBytes(feature->original_hex);
    if (feature->kind == generated::FeatureKind::Capture) {
        const auto plan = BuildCaptureHookPlan(
            name,
            reinterpret_cast<std::uint8_t*>(target_address),
            cave,
            original,
            feature->overwrite_len,
            CaptureRegisters(*feature));
        const auto result = hook_manager_.Enable(plan.request);
        if (!result.ok) {
            return {};
        }
        for (const auto& binding : plan.slot_bindings) {
            resource_state_.TrackCaptureSlot(binding.feature_name, binding.slot_name, binding.slot_address);
        }
        logger_.Info(std::string("hook_enabled:") + name);
        return "{\"name\":" + JsonString(name) + ",\"active\":true,\"slotCount\":" + std::to_string(plan.slot_bindings.size()) + "}";
    }

    const auto stub = BuildInstantResearchStub(
        reinterpret_cast<std::uintptr_t>(cave),
        target_address + feature->overwrite_len,
        original);
    std::memcpy(cave, stub.code.data(), stub.code.size());

    HookRequest request;
    request.name = name;
    request.target = reinterpret_cast<std::uint8_t*>(target_address);
    request.cave = cave;
    request.original = original;
    request.overwrite_len = feature->overwrite_len;
    const auto result = hook_manager_.Enable(request);
    if (!result.ok) {
        return {};
    }
    logger_.Info(std::string("hook_enabled:") + name);
    return "{\"name\":" + JsonString(name) + ",\"active\":true,\"slotCount\":0}";
}

std::string RuntimeController::ResourceReadPayload(std::string_view line) {
    const std::string name = ExtractJsonString(line, "name");
    const auto* resource = FindResource(name);
    if (resource == nullptr) {
        return {};
    }

    const bool resource_state_search = IsResourceStateBacked(*resource) && !resource_state_.HasFeatureCapture(resource->feature_name);
    const ULONGLONG started = GetTickCount64();
    if (resource_state_search) {
        logger_.Info(std::string("resource_state_search_start:") + resource->id);
    }
    const auto result = resource_state_.Read(*resource);
    if (!result.ok) {
        if (resource_state_search) {
            logger_.Warn(std::string("resource_state_search_failed_ms:")
                + resource->id
                + ":"
                + std::to_string(GetTickCount64() - started));
        }
        return {};
    }
    if (resource_state_search) {
        logger_.Info(std::string("resource_state_search_ready_ms:")
            + resource->id
            + ":"
            + result.source
            + ":"
            + std::to_string(GetTickCount64() - started));
    }

    return "{\"name\":" + JsonString(resource->id)
        + ",\"address\":" + std::to_string(result.address)
        + ",\"source\":" + JsonString(result.source)
        + ",\"value\":" + std::to_string(result.value)
        + "}";
}

std::string RuntimeController::ResourceWritePayload(std::string_view line) {
    const std::string name = ExtractJsonString(line, "name");
    const auto value = static_cast<std::int32_t>(ExtractJsonInt(line, "value", 0));
    return WriteResourceValue(name, value);
}

std::string RuntimeController::DebugResourcePayload(std::string_view line, bool write) {
    const std::string name = ExtractJsonString(line, "name");
    const auto value = static_cast<std::int32_t>(ExtractJsonInt(line, "value", 0));
    const std::string payload = resource_state_.DebugProbe(name, value, write);
    if (!payload.empty()) {
        logger_.Info(std::string(write ? "debug_resource_write_probe:" : "debug_resource_probe:")
            + (name.empty() ? "all" : name));
    }
    return payload;
}

std::string RuntimeController::WriteResourceValue(const std::string& name, std::int32_t value) {
    const auto* resource = FindResource(name);
    if (resource == nullptr) {
        return {};
    }

    const bool resource_state_search = IsResourceStateBacked(*resource) && !resource_state_.HasFeatureCapture(resource->feature_name);
    const ULONGLONG started = GetTickCount64();
    if (resource_state_search) {
        logger_.Info(std::string("resource_state_search_start:") + resource->id);
    }
    const auto result = resource_state_.Write(*resource, value);
    if (!result.ok) {
        if (resource_state_search) {
            logger_.Warn(std::string("resource_state_search_failed_ms:")
                + resource->id
                + ":"
                + std::to_string(GetTickCount64() - started));
        }
        return {};
    }
    if (resource_state_search) {
        logger_.Info(std::string("resource_state_search_ready_ms:")
            + resource->id
            + ":"
            + result.source
            + ":"
            + std::to_string(GetTickCount64() - started));
    }

    logger_.Info(std::string("resource_written:")
        + resource->id
        + ":"
        + result.source
        + ":"
        + (result.retained ? "retained" : "overwritten"));
    return "{\"name\":" + JsonString(resource->id)
        + ",\"address\":" + std::to_string(result.address)
        + ",\"source\":" + JsonString(result.source)
        + ",\"value\":" + std::to_string(result.value)
        + ",\"retained\":" + (result.retained ? "true" : "false")
        + "}";
}

void RuntimeController::EnableStartupCaptureHooks() {
    if (!module_loaded_) {
        return;
    }
    for (const char* name : {"init", "wood", "stone", "iron"}) {
        if (hook_manager_.IsActive(name)) {
            continue;
        }
        if (!resolved_.contains(name)) {
            logger_.Warn(std::string("auto_hook_unresolved:") + name);
            continue;
        }
        const std::string payload = SetHookActive(name, true);
        if (payload.empty()) {
            logger_.Warn(std::string("auto_hook_failed:") + name);
        } else {
            logger_.Info(std::string("auto_hook_enabled:") + name);
        }
    }
}

OverlayActionResult RuntimeController::HandleOverlayAction(const OverlayActionRequest& request) {
    std::lock_guard lock(state_mutex_);
    if (request.command == "refresh") {
        RefreshOverlaySnapshot();
        return {true, "refreshed"};
    }
    if (request.command == "resource.write") {
        const std::string payload = WriteResourceValue(request.name, static_cast<std::int32_t>(request.value));
        RefreshOverlaySnapshot();
        if (payload.empty()) {
            return {false, request.name + " is not ready yet"};
        }
        if (payload.find("\"retained\":false") != std::string::npos) {
            return {false, request.name + " write was overwritten by the game state"};
        }
        return {true, request.name + " set to " + std::to_string(request.value)};
    }
    if (request.command == "hook.toggle") {
        const std::string payload = SetHookActive(request.name, request.enabled);
        RefreshOverlaySnapshot();
        if (payload.empty()) {
            return {false, request.name + " hook is not ready"};
        }
        return {true, request.name + (request.enabled ? " enabled" : " disabled")};
    }
    if (request.command == "shutdown") {
        logger_.Info("overlay_shutdown_requested");
        RestoreHooks();
        overlay_.Hide();
        ScheduleShutdown();
        return {true, "trainer is unloading"};
    }
    return {false, "unknown overlay action"};
}

void RuntimeController::RestoreHooks() {
    (void)hook_manager_.DisableAll();
    for (auto& [name, cave] : owned_caves_) {
        if (cave != nullptr) {
            VirtualFree(cave, 0, MEM_RELEASE);
        }
    }
    owned_caves_.clear();
}

void RuntimeController::ScheduleShutdown() {
    if (shutdown_scheduled_.exchange(true)) {
        return;
    }
    std::thread([this] {
        Sleep(100);
        Stop();
        if (self_unload_ && module_ != nullptr) {
            FreeLibraryAndExitThread(module_, 0);
        }
    }).detach();
}

}  // namespace diplomacy
