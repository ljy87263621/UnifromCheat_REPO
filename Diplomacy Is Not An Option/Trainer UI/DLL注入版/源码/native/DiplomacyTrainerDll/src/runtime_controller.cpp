#include "diplomacy/runtime_controller.h"

#include <cmath>
#include <cstring>
#include <cctype>
#include <limits>
#include <sstream>
#include <thread>
#include <vector>

#include "diplomacy/capture_hook_planner.h"
#include "diplomacy/embedded_bridge.h"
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

const generated::ExpansionDefinition* FindExpansion(std::string_view id) {
    for (const auto& expansion : generated::kExpansionDefinitions) {
        if (id == expansion.id) {
            return &expansion;
        }
    }
    return nullptr;
}

bool ExpansionCanEnable(const generated::ExpansionDefinition& expansion) {
    return std::string_view(expansion.status) == "confirmed"
        || std::string_view(expansion.status) == "runtime-ready";
}

std::string FeatureParamListForExpansion(std::string_view feature_id) {
    std::ostringstream out;
    out << '[';
    std::size_t count = 0;
    for (const auto& parameter : generated::kFeatureParamDefinitions) {
        if (feature_id != parameter.feature_id) {
            continue;
        }
        if (count++ != 0) {
            out << ',';
        }
        out << "{\"id\":" << JsonString(parameter.id)
            << ",\"labelKey\":" << JsonString(parameter.label_key)
            << ",\"valueType\":" << JsonString(parameter.value_type)
            << ",\"control\":" << JsonString(parameter.control)
            << ",\"default\":" << parameter.default_value
            << ",\"range\":{\"min\":" << parameter.min_value
            << ",\"max\":" << parameter.max_value
            << ",\"step\":" << parameter.step
            << "},\"unit\":" << JsonString(parameter.unit)
            << ",\"status\":" << JsonString(parameter.status)
            << '}';
    }
    out << ']';
    return out.str();
}

std::string ExpansionJson(const generated::ExpansionDefinition& expansion) {
    std::ostringstream out;
    out << "{\"id\":" << JsonString(expansion.id)
        << ",\"labelKey\":" << JsonString(expansion.label_key)
        << ",\"displayName\":" << JsonString(expansion.display_name)
        << ",\"priority\":" << expansion.priority
        << ",\"status\":" << JsonString(expansion.status)
        << ",\"canEnable\":" << (ExpansionCanEnable(expansion) ? "true" : "false")
        << ",\"externalStatus\":" << JsonString(expansion.external_status)
        << ",\"externalStrategy\":" << JsonString(expansion.external_strategy)
        << ",\"internalStrategy\":" << JsonString(expansion.internal_strategy)
        << ",\"sdkClues\":[";
    for (std::size_t index = 0; index < expansion.sdk_clue_count; ++index) {
        if (index != 0) {
            out << ',';
        }
        out << JsonString(expansion.sdk_clues[index]);
    }
    out << "],\"hookFeatureNames\":[";
    for (std::size_t index = 0; index < expansion.hook_feature_name_count; ++index) {
        if (index != 0) {
            out << ',';
        }
        out << JsonString(expansion.hook_feature_names[index]);
    }
    out << "],\"parameters\":" << FeatureParamListForExpansion(expansion.id)
        << ",\"verificationNotes\":[";
    for (std::size_t index = 0; index < expansion.verification_note_count; ++index) {
        if (index != 0) {
            out << ',';
        }
        out << JsonString(expansion.verification_notes[index]);
    }
    out << "]}";
    return out.str();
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

bool ContainsJsonKey(std::string_view json, std::string_view key) {
    return json.find("\"" + std::string(key) + "\"") != std::string_view::npos;
}

std::vector<std::string> ManagedFeatureNames() {
    return {"sandbox_mode", "instant_build", "instant_train", "free_build_train"};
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

void SkipJsonWhitespace(std::string_view json, std::size_t& pos) {
    while (pos < json.size() && std::isspace(static_cast<unsigned char>(json[pos])) != 0) {
        ++pos;
    }
}

bool ParseJsonObjectKey(std::string_view json, std::size_t& pos, std::string& value) {
    SkipJsonWhitespace(json, pos);
    if (pos >= json.size() || json[pos] != '"') {
        return false;
    }

    value.clear();
    bool escaped = false;
    for (++pos; pos < json.size(); ++pos) {
        const char ch = json[pos];
        if (escaped) {
            switch (ch) {
                case 'n':
                    value.push_back('\n');
                    break;
                case 'r':
                    value.push_back('\r');
                    break;
                case 't':
                    value.push_back('\t');
                    break;
                default:
                    value.push_back(ch);
                    break;
            }
            escaped = false;
            continue;
        }
        if (ch == '\\') {
            escaped = true;
            continue;
        }
        if (ch == '"') {
            ++pos;
            return true;
        }
        value.push_back(ch);
    }
    return false;
}

bool ParseJsonIntValue(std::string_view json, std::size_t& pos, std::int64_t& value) {
    SkipJsonWhitespace(json, pos);
    if (pos >= json.size()) {
        return false;
    }

    bool negative = false;
    if (json[pos] == '-') {
        negative = true;
        ++pos;
    }
    if (pos >= json.size() || std::isdigit(static_cast<unsigned char>(json[pos])) == 0) {
        return false;
    }

    std::int64_t parsed = 0;
    while (pos < json.size() && std::isdigit(static_cast<unsigned char>(json[pos])) != 0) {
        parsed = parsed * 10 + (json[pos] - '0');
        ++pos;
    }
    value = negative ? -parsed : parsed;
    return true;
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
    ConfigureOverlayHotkeys();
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
    (void)RestoreManagedFeatures();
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
    if (command == "hotkey.list") {
        return OkResponse(id, hotkeys_.ListJson());
    }
    if (command == "hotkey.set") {
        const HotkeySetResult result = HotkeySetPayload(line);
        if (!result.ok) {
            logger_.Warn(std::string("hotkey_set_failed:") + result.message);
            return ErrorResponse(id, HotkeyErrorCode(result.error), result.message);
        }
        ConfigureOverlayHotkeys();
        logger_.Info("hotkey_set");
        RefreshOverlaySnapshot();
        return OkResponse(id, result.payload);
    }
    if (command == "hotkey.clear") {
        const HotkeySetResult result = HotkeyClearPayload(line);
        if (!result.ok) {
            logger_.Warn(std::string("hotkey_clear_failed:") + result.message);
            return ErrorResponse(id, HotkeyErrorCode(result.error), result.message);
        }
        ConfigureOverlayHotkeys();
        logger_.Info("hotkey_cleared");
        RefreshOverlaySnapshot();
        return OkResponse(id, result.payload);
    }
    if (command == "hotkey.trigger") {
        const std::string payload = HotkeyTriggerPayload(line);
        if (payload.empty()) {
            return ErrorResponse(id, "hotkey_unsupported", "unknown or unsupported hotkey action");
        }
        RefreshOverlaySnapshot();
        return OkResponse(id, payload);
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
    if (command == "feature.param.get") {
        const std::string payload = FeatureParamGetPayload(line);
        if (payload.empty()) {
            return ErrorResponse(id, "invalid_request", "unknown feature parameter");
        }
        return OkResponse(id, payload);
    }
    if (command == "feature.param.set") {
        const FeatureParamSetResult result = FeatureParamSetPayload(line);
        if (!result.ok) {
            logger_.Warn(std::string("feature_param_rejected:") + result.message);
            const char* code = result.error == FeatureParamError::OutOfRange ? "write_rejected" : "invalid_request";
            return ErrorResponse(id, code, result.message);
        }
        if (result.applied) {
            logger_.Info(std::string("feature_param_set:") + result.message);
        } else {
            logger_.Warn(std::string("feature_param_set_inactive:") + result.message);
        }
        RefreshOverlaySnapshot();
        return OkResponse(id, result.payload);
    }
    if (command == "feature.tick") {
        const std::string payload = FeatureTickPayload();
        if (payload.empty()) {
            return ErrorResponse(id, "managed_feature_unavailable", "Managed feature bridge is not available");
        }
        RefreshOverlaySnapshot();
        return OkResponse(id, payload);
    }
    if (command == "sponsor.status") {
        return OkResponse(id, SponsorStatusPayload());
    }
    if (command == "sponsor.activate") {
        const std::string payload = SponsorActivatePayload(line);
        if (!ExtractJsonBool(payload, "active", false)) {
            return ErrorResponse(id, "sponsor_activation_failed", ExtractJsonString(payload, "message"));
        }
        logger_.Info("sponsor_access_activated");
        RefreshOverlaySnapshot();
        return OkResponse(id, payload);
    }
    if (command == "unit.current") {
        if (!HasSponsorAccess()) {
            return ErrorResponse(id, "sponsor_required", "Unit Editor requires sponsor access");
        }
        const std::string payload = UnitCurrentPayload();
        if (payload.empty()) {
            return ErrorResponse(id, "managed_feature_unavailable", "Managed unit editor bridge is not available");
        }
        return OkResponse(id, payload);
    }
    if (command == "unit.set") {
        if (!HasSponsorAccess()) {
            return ErrorResponse(id, "sponsor_required", "Unit Editor requires sponsor access");
        }
        const std::string payload = UnitSetPayload(line);
        if (payload.empty()) {
            return ErrorResponse(id, "invalid_request", "unit.set requires payload.fieldId and numeric payload.value");
        }
        RefreshOverlaySnapshot();
        return OkResponse(id, payload);
    }
    if (command == "feature.verify") {
        const std::string payload = FeatureVerifyPayload(line);
        if (payload.empty()) {
            return ErrorResponse(id, "invalid_request", "unknown feature");
        }
        logger_.Info("feature_verify_requested");
        return OkResponse(id, payload);
    }
    if (command == "feature.state") {
        const std::string_view payload_object = ExtractJsonObject(line, "payload");
        std::string name = ExtractJsonString(payload_object, "id");
        if (name.empty()) {
            name = ExtractJsonString(payload_object, "name");
        }
        if (!name.empty() && !IsManagedFeatureSupported(name)) {
            return ErrorResponse(id, "invalid_request", "feature.state supports managed semantic ECS features only");
        }
        const std::string payload = FeatureStatePayload(line);
        if (payload.empty()) {
            return ErrorResponse(id, "managed_feature_unavailable", "Managed feature bridge is not available");
        }
        RefreshOverlaySnapshot();
        return OkResponse(id, payload);
    }
    if (command == "feature.set") {
        const std::string_view payload_object = ExtractJsonObject(line, "payload");
        std::string name = ExtractJsonString(payload_object, "id");
        if (name.empty()) {
            name = ExtractJsonString(payload_object, "name");
        }
        if (name.empty()) {
            return ErrorResponse(id, "invalid_request", "feature.set requires payload.id");
        }
        if (!IsManagedFeatureSupported(name)) {
            return ErrorResponse(id, "phase_gate_locked", "feature.set currently supports managed semantic ECS features only");
        }
        if (!ContainsJsonKey(payload_object, "enabled")) {
            return ErrorResponse(id, "invalid_request", "feature.set requires boolean payload.enabled");
        }
        const std::string payload = FeatureSetPayload(line);
        if (payload.empty()) {
            return ErrorResponse(id, "managed_feature_unavailable", "Managed feature bridge is not available");
        }
        const bool applied = ExtractJsonBool(payload, "applied", false);
        const std::string reason = ExtractJsonString(payload, "reason");
        if (applied) {
            logger_.Info(std::string("managed_feature_set:") + name);
        } else {
            logger_.Warn(std::string("managed_feature_not_applied:") + name + ":" + reason);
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
        const std::string_view payload_object = ExtractJsonObject(line, "payload");
        const std::string name = ExtractJsonString(payload_object, "name");
        if (name.empty()) {
            return ErrorResponse(id, "invalid_request", "resource.write requires payload.name");
        }
        constexpr std::int64_t missing_value = std::numeric_limits<std::int64_t>::min();
        const std::int64_t requested_value = ExtractJsonInt(payload_object, "value", missing_value);
        if (requested_value == missing_value) {
            return ErrorResponse(id, "invalid_request", "resource.write requires numeric payload.value");
        }
        if (requested_value < std::numeric_limits<std::int32_t>::min()
            || requested_value > std::numeric_limits<std::int32_t>::max()) {
            return ErrorResponse(id, "write_rejected", "resource.write value is outside int32 range");
        }
        const std::string payload = WriteResourceValue(name, static_cast<std::int32_t>(requested_value));
        if (payload.empty()) {
            return ErrorResponse(id, "resource_state_unresolved", "Resource capture slots are not available yet");
        }
        RefreshOverlaySnapshot();
        return OkResponse(id, payload);
    }
    if (command == "resource.batchWrite") {
        const ResourceBatchResult result = ResourceBatchWritePayload(line);
        if (!result.ok) {
            logger_.Warn(std::string("resource_batch_rejected:") + result.message);
            return ErrorResponse(id, result.error_code, result.message);
        }
        logger_.Info(std::string("resource_batch_write:")
            + std::to_string(result.applied)
            + "/"
            + std::to_string(result.applied + result.failed));
        RefreshOverlaySnapshot();
        return OkResponse(id, result.payload);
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
        const std::string managed_restore = RestoreManagedFeatures();
        RestoreHooks();
        overlay_.Hide();
        ScheduleShutdown();
        return OkResponse(id, "{\"restored\":true,\"active\":" + ActiveHookMapJson()
            + ",\"managedFeatures\":" + ManagedFeatureMapJson()
            + ",\"managedRestore\":" + (managed_restore.empty() ? "null" : managed_restore)
            + "}");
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
        << ",\"packageMode\":\"minimal_embedded_bridge\""
        << ",\"bridgeAssembly\":" << JsonString(kManagedBridgeAssemblyName)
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
        + ",\"managedFeatures\":"
        + ManagedFeatureMapJson()
        + ",\"resourceStateReady\":"
        + (resource_state_.HasAnyCapture() ? "true" : "false")
        + ",\"featureParams\":"
        + feature_params_.StatusJson()
        + ",\"hotkeys\":"
        + hotkeys_.ListJson()
        + ",\"bridge\":"
        + EmbeddedManagedBridgeStatusJson()
        + ",\"sponsor\":"
        + SponsorStatusPayload()
        + ",\"package\":{\"mode\":\"minimal_embedded_bridge\",\"sizeLimitBytes\":52428800}"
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

std::string RuntimeController::ManagedFeatureMapJson() const {
    std::ostringstream out;
    out << '{';
    const auto names = ManagedFeatureNames();
    for (std::size_t index = 0; index < names.size(); ++index) {
        if (index != 0) {
            out << ',';
        }
        const auto found = managed_features_.find(names[index]);
        const bool active = found != managed_features_.end() && found->second;
        out << JsonString(names[index]) << ':' << (active ? "true" : "false");
    }
    out << '}';
    return out.str();
}

std::string RuntimeController::OverlaySnapshotText() const {
    std::ostringstream out;
    out << "Diplomacy Trainer DLL - Phase 10 Overlay\n"
        << "F10: show/hide | Mode: interactive | Package: minimal\n"
        << "PID: " << pid_ << "\n"
        << "Pipe: " << WideToUtf8(PipeName()) << "\n"
        << "Module: " << (module_loaded_ ? "loaded" : "not loaded") << " (" << generated::kModuleName << ")\n"
        << "Hotkeys: " << hotkeys_.ListJson() << "\n"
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
        << "\nParams:";
    for (const auto& parameter : generated::kFeatureParamDefinitions) {
        out << " " << parameter.id << "=" << feature_params_.Value(parameter.id);
    }
    out << "\nParamStates:";
    for (const auto& parameter : generated::kFeatureParamDefinitions) {
        out << " " << parameter.id << "=" << parameter.status;
    }
    out << "\nManagedFeatures:";
    for (const auto& name : ManagedFeatureNames()) {
        const auto found = managed_features_.find(name);
        out << " " << name << "=" << (found != managed_features_.end() && found->second ? "ON" : "off");
    }
    out << "\nBridge: " << kManagedBridgeAssemblyName
        << "\nFeature parameters apply through the managed semantic ECS bridge when that bridge is available."
        << "\nOverlay accepts resource value input; Apply writes one resource, Apply all writes ready resources.";
    return out.str();
}

std::string RuntimeController::SponsorStatusPayload() const {
    return sponsor_activation_.StatusJson();
}

std::string RuntimeController::SponsorActivatePayload(std::string_view line) {
    const std::string_view payload = ExtractJsonObject(line, "payload");
    const std::string activation_key = ExtractJsonString(payload, "activationKey");
    const SponsorActivationState state = sponsor_activation_.Activate(activation_key);
    std::string json = "{\"machineCode\":" + JsonString(state.machine_code)
        + ",\"active\":" + (state.active ? "true" : "false")
        + ",\"issuer\":" + JsonString(state.issuer)
        + ",\"message\":" + JsonString(state.message)
        + ",\"expiresAtUtc\":";
    json += state.expires_at_utc.empty() ? "null" : JsonString(state.expires_at_utc);
    return json + "}";
}

bool RuntimeController::HasSponsorAccess() const {
    return sponsor_activation_.GetCurrentState().active;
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

RuntimeController::ResourceBatchResult RuntimeController::ResourceBatchWritePayload(std::string_view line) {
    const std::string_view payload = ExtractJsonObject(line, "payload");
    const std::string_view resources = ExtractJsonObject(payload, "resources");
    if (resources.empty()) {
        return {false, "invalid_request", "resource.batchWrite requires payload.resources object"};
    }

    std::vector<ResourceBatchItem> items;
    std::size_t pos = 0;
    SkipJsonWhitespace(resources, pos);
    if (pos >= resources.size() || resources[pos] != '{') {
        return {false, "invalid_request", "payload.resources must be an object"};
    }
    ++pos;

    while (true) {
        SkipJsonWhitespace(resources, pos);
        if (pos < resources.size() && resources[pos] == '}') {
            ++pos;
            break;
        }

        std::string name;
        if (!ParseJsonObjectKey(resources, pos, name)) {
            return {false, "invalid_request", "payload.resources keys must be resource names"};
        }

        SkipJsonWhitespace(resources, pos);
        if (pos >= resources.size() || resources[pos] != ':') {
            return {false, "invalid_request", "payload.resources must map resource names to integer values"};
        }
        ++pos;

        const auto* resource = FindResource(name);
        if (resource == nullptr) {
            return {false, "invalid_request", "unknown resource in payload.resources: " + name};
        }
        for (const auto& item : items) {
            if (item.name == name) {
                return {false, "invalid_request", "duplicate resource in payload.resources: " + name};
            }
        }

        std::int64_t requested_value = 0;
        if (!ParseJsonIntValue(resources, pos, requested_value)) {
            return {false, "invalid_request", "payload.resources values must be integers"};
        }
        if (requested_value < std::numeric_limits<std::int32_t>::min()
            || requested_value > std::numeric_limits<std::int32_t>::max()) {
            return {false, "write_rejected", "resource.batchWrite value is outside int32 range: " + name};
        }

        SkipJsonWhitespace(resources, pos);
        if (pos >= resources.size()) {
            return {false, "invalid_request", "payload.resources object is not closed"};
        }
        items.push_back({name, static_cast<std::int32_t>(requested_value)});

        if (resources[pos] == ',') {
            ++pos;
            continue;
        }
        if (resources[pos] == '}') {
            ++pos;
            break;
        }
        return {false, "invalid_request", "payload.resources values must be integers"};
    }

    SkipJsonWhitespace(resources, pos);
    if (pos != resources.size()) {
        return {false, "invalid_request", "payload.resources must be a flat resource object"};
    }
    if (items.empty()) {
        return {false, "invalid_request", "resource.batchWrite requires at least one resource"};
    }

    return WriteResourceBatchValues(items);
}

RuntimeController::ResourceBatchResult RuntimeController::WriteResourceBatchValues(const std::vector<ResourceBatchItem>& items) {
    if (items.empty()) {
        return {false, "invalid_request", "resource batch is empty"};
    }

    ResourceBatchResult result;
    result.ok = true;
    std::ostringstream out;
    out << "{\"requested\":" << items.size()
        << ",\"results\":[";

    for (std::size_t index = 0; index < items.size(); ++index) {
        if (index != 0) {
            out << ',';
        }

        const auto& item = items[index];
        const std::string payload = WriteResourceValue(item.name, item.value);
        if (payload.empty()) {
            ++result.failed;
            logger_.Warn(std::string("resource_batch_write_failed:") + item.name);
            out << "{\"name\":" << JsonString(item.name)
                << ",\"ok\":false,\"error\":\"resource_state_unresolved\"}";
            continue;
        }

        ++result.applied;
        out << "{\"name\":" << JsonString(item.name)
            << ",\"ok\":true,\"result\":" << payload << "}";
    }

    const bool complete = result.failed == 0;
    const bool partial = result.applied != 0 && result.failed != 0;
    result.message = complete
        ? ("batch applied " + std::to_string(result.applied) + " resources")
        : ("batch applied " + std::to_string(result.applied) + "/" + std::to_string(items.size()) + " resources");
    out << "],\"applied\":" << result.applied
        << ",\"failed\":" << result.failed
        << ",\"complete\":" << (complete ? "true" : "false")
        << ",\"partial\":" << (partial ? "true" : "false")
        << ",\"message\":" << JsonString(result.message)
        << "}";
    result.payload = out.str();
    return result;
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

std::string RuntimeController::FeatureParamGetPayload(std::string_view line) {
    const std::string_view payload = ExtractJsonObject(line, "payload");
    const std::string param_id = ExtractJsonString(payload, "id");
    if (param_id.empty()) {
        return feature_params_.GetAll();
    }
    return feature_params_.Get(param_id);
}

FeatureParamSetResult RuntimeController::FeatureParamSetPayload(std::string_view line) {
    const std::string_view payload = ExtractJsonObject(line, "payload");
    const std::string param_id = ExtractJsonString(payload, "id");
    if (param_id.empty()) {
        return {false, FeatureParamError::UnknownParam, {}, "feature.param.set requires payload.id", false};
    }
    double value = ExtractJsonDouble(payload, "value", std::numeric_limits<double>::quiet_NaN());
    if (std::isnan(value)) {
        value = ExtractJsonDouble(payload, "multiplier", std::numeric_limits<double>::quiet_NaN());
    }
    if (std::isnan(value)) {
        return {false, FeatureParamError::UnknownParam, {}, "feature.param.set requires numeric payload.value or payload.multiplier", false};
    }
    return SetFeatureParamState(param_id, value);
}

FeatureParamSetResult RuntimeController::SetFeatureParamState(const std::string& param_id, double value) {
    FeatureParamSetResult result = feature_params_.Set(param_id, value);
    if (!result.ok) {
        return result;
    }

    const std::string managed = resource_state_.SetManagedParam(param_id, value);
    if (!managed.empty()) {
        feature_params_.ApplyManagedResult(param_id, managed);
    }
    if (!managed.empty() && ExtractJsonBool(managed, "ok", false)) {
        result.applied = ExtractJsonBool(managed, "applied", result.applied);
        const std::string reason = ExtractJsonString(managed, "reason");
        result.message = param_id + " set to " + std::to_string(value) + "x (runtime "
            + (reason.empty() ? "applied" : reason) + ")";
    } else {
        result.applied = false;
        result.message = param_id + " set to " + std::to_string(value) + "x (managed bridge unavailable)";
    }
    result.payload = feature_params_.Get(param_id);
    return result;
}

std::string RuntimeController::FeatureVerifyPayload(std::string_view line) const {
    const std::string_view payload = ExtractJsonObject(line, "payload");
    std::string feature_id = ExtractJsonString(payload, "id");
    if (feature_id.empty()) {
        feature_id = ExtractJsonString(payload, "name");
    }
    if (feature_id.empty()) {
        std::ostringstream out;
        out << "{\"features\":[";
        for (std::size_t index = 0; index < generated::kExpansionDefinitions.size(); ++index) {
            if (index != 0) {
                out << ',';
            }
            out << ExpansionJson(generated::kExpansionDefinitions[index]);
        }
        out << "]}";
        return out.str();
    }

    const auto* expansion = FindExpansion(feature_id);
    if (expansion == nullptr) {
        return {};
    }
    return ExpansionJson(*expansion);
}

std::string RuntimeController::FeatureStatePayload(std::string_view line) {
    const std::string_view payload = ExtractJsonObject(line, "payload");
    std::string feature_id = ExtractJsonString(payload, "id");
    if (feature_id.empty()) {
        feature_id = ExtractJsonString(payload, "name");
    }
    if (!feature_id.empty()) {
        const std::string state = resource_state_.ManagedFeatureState(feature_id);
        if (state.empty() || !ExtractJsonBool(state, "ok", false)) {
            return {};
        }
        managed_features_[feature_id] = ExtractJsonBool(state, "enabled", false);
        return state;
    }

    std::ostringstream out;
    out << "{\"features\":[";
    const auto names = ManagedFeatureNames();
    for (std::size_t index = 0; index < names.size(); ++index) {
        const std::string state = resource_state_.ManagedFeatureState(names[index]);
        if (state.empty() || !ExtractJsonBool(state, "ok", false)) {
            return {};
        }
        managed_features_[names[index]] = ExtractJsonBool(state, "enabled", false);
        if (index != 0) {
            out << ',';
        }
        out << state;
    }
    out << "]}";
    return out.str();
}

std::string RuntimeController::FeatureSetPayload(std::string_view line) {
    const std::string_view payload = ExtractJsonObject(line, "payload");
    std::string feature_id = ExtractJsonString(payload, "id");
    if (feature_id.empty()) {
        feature_id = ExtractJsonString(payload, "name");
    }
    if (feature_id.empty() || !IsManagedFeatureSupported(feature_id)) {
        return {};
    }
    const bool enabled = ExtractJsonBool(payload, "enabled", false);
    return SetManagedFeatureState(feature_id, enabled);
}

std::string RuntimeController::FeatureTickPayload() {
    return resource_state_.TickManagedFeatures();
}

std::string RuntimeController::UnitCurrentPayload() {
    return resource_state_.CurrentUnitState();
}

std::string RuntimeController::UnitSetPayload(std::string_view line) {
    const std::string_view payload_object = ExtractJsonObject(line, "payload");
    constexpr std::int64_t missing = std::numeric_limits<std::int64_t>::min();
    std::int64_t field = ExtractJsonInt(payload_object, "fieldId", missing);
    if (field == missing) {
        field = ExtractJsonInt(payload_object, "id", missing);
    }
    if (field == missing || field < std::numeric_limits<std::int32_t>::min() || field > std::numeric_limits<std::int32_t>::max()) {
        return {};
    }
    double value = ExtractJsonDouble(payload_object, "value", std::numeric_limits<double>::quiet_NaN());
    if (std::isnan(value)) {
        value = ExtractJsonDouble(payload_object, "scaledValue", std::numeric_limits<double>::quiet_NaN());
    }
    if (std::isnan(value)) {
        return {};
    }
    return resource_state_.SetCurrentUnitField(static_cast<std::int32_t>(field), value);
}

HotkeySetResult RuntimeController::HotkeySetPayload(std::string_view line) {
    const std::string_view payload = ExtractJsonObject(line, "payload");
    std::string action_id = ExtractJsonString(payload, "id");
    if (action_id.empty()) {
        action_id = ExtractJsonString(payload, "action");
    }
    if (action_id.empty()) {
        return {false, HotkeyError::UnknownAction, {}, "hotkey.set requires payload.id"};
    }
    const std::string binding = ExtractJsonString(payload, "binding");
    if (binding.empty()) {
        return {false, HotkeyError::UnsupportedBinding, {}, "hotkey.set requires payload.binding"};
    }
    return hotkeys_.Set(action_id, binding);
}

HotkeySetResult RuntimeController::HotkeyClearPayload(std::string_view line) {
    const std::string_view payload = ExtractJsonObject(line, "payload");
    std::string action_id = ExtractJsonString(payload, "id");
    if (action_id.empty()) {
        action_id = ExtractJsonString(payload, "action");
    }
    if (action_id.empty()) {
        return {false, HotkeyError::UnknownAction, {}, "hotkey.clear requires payload.id"};
    }
    return hotkeys_.Clear(action_id);
}

std::string RuntimeController::HotkeyTriggerPayload(std::string_view line) {
    const std::string_view payload = ExtractJsonObject(line, "payload");
    std::string action_id = ExtractJsonString(payload, "id");
    if (action_id.empty()) {
        action_id = ExtractJsonString(payload, "action");
    }
    if (action_id.empty()) {
        action_id = ExtractJsonString(line, "action");
    }
    std::string message;
    if (action_id.empty() || !TriggerHotkeyAction(action_id, message)) {
        return {};
    }
    logger_.Info(std::string("hotkey_triggered:") + action_id);
    return "{\"id\":" + JsonString(action_id)
        + ",\"triggered\":true,\"message\":" + JsonString(message)
        + "}";
}

std::string RuntimeController::SetManagedFeatureState(const std::string& name, bool enabled) {
    const std::string state = resource_state_.SetManagedFeature(name, enabled);
    if (state.empty() || !ExtractJsonBool(state, "ok", false)) {
        return {};
    }
    managed_features_[name] = ExtractJsonBool(state, "enabled", false);
    return state;
}

bool RuntimeController::TriggerHotkeyAction(std::string_view action_id, std::string& message) {
    const HotkeyBinding* binding = hotkeys_.Find(action_id);
    if (binding == nullptr) {
        message = "unknown hotkey action";
        return false;
    }

    if (binding->command == "overlay.toggle") {
        overlay_.Toggle();
        message = "overlay toggled";
        return true;
    }
    if (binding->command == "overlay.show") {
        overlay_.Show();
        message = "overlay shown";
        return true;
    }
    if (binding->command == "overlay.hide") {
        overlay_.Hide();
        message = "overlay hidden";
        return true;
    }
    if (binding->command == "section.toggle") {
        overlay_.ToggleSection(binding->target);
        message = binding->target + " section toggled";
        return true;
    }
    if (binding->command == "hook.toggle") {
        const bool active = hook_manager_.IsActive(binding->target);
        const std::string payload = SetHookActive(binding->target, !active);
        if (payload.empty()) {
            message = binding->target + " hook is not ready";
            return false;
        }
        message = binding->target + (active ? " disabled" : " enabled");
        return true;
    }
    if (binding->command == "feature.toggle") {
        const auto found = managed_features_.find(binding->target);
        const bool active = found != managed_features_.end() && found->second;
        const std::string payload = SetManagedFeatureState(binding->target, !active);
        if (payload.empty() || !ExtractJsonBool(payload, "applied", false)) {
            message = binding->target + " managed feature is not available";
            return false;
        }
        message = binding->target + (active ? " disabled" : " enabled");
        return true;
    }
    if (binding->command == "feature.param.set") {
        const FeatureParamSetResult result = SetFeatureParamState(binding->target, binding->value);
        message = result.message;
        return result.ok;
    }

    message = "unsupported hotkey action command";
    return false;
}

void RuntimeController::ConfigureOverlayHotkeys() {
    std::vector<OverlayHotkeyBinding> bindings;
    for (const HotkeyBinding& binding : hotkeys_.RegisterableBindings()) {
        bindings.push_back(OverlayHotkeyBinding{
            binding.registration_id,
            binding.action_id,
            binding.binding,
            binding.modifiers,
            binding.key,
        });
    }
    overlay_.ConfigureHotkeys(std::move(bindings));
}

bool RuntimeController::IsManagedFeatureSupported(std::string_view name) const {
    for (const auto& feature_name : ManagedFeatureNames()) {
        if (name == feature_name) {
            return true;
        }
    }
    return false;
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
        (void)FeatureTickPayload();
        RefreshOverlaySnapshot();
        return {true, "refreshed"};
    }
    if (request.command == "hotkey.trigger") {
        std::string message;
        const bool ok = TriggerHotkeyAction(request.name, message);
        RefreshOverlaySnapshot();
        return {ok, message};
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
        return {true, request.name + " set to " + std::to_string(static_cast<std::int32_t>(request.value))};
    }
    if (request.command == "resource.batchWrite") {
        std::vector<ResourceBatchItem> items;
        items.reserve(request.values.size());
        for (const auto& [name, value] : request.values) {
            if (value < static_cast<double>(std::numeric_limits<std::int32_t>::min())
                || value > static_cast<double>(std::numeric_limits<std::int32_t>::max())) {
                return {false, name + " is outside int32 range"};
            }
            items.push_back({name, static_cast<std::int32_t>(value)});
        }
        const ResourceBatchResult result = WriteResourceBatchValues(items);
        RefreshOverlaySnapshot();
        if (!result.ok) {
            return {false, result.message};
        }
        return {result.failed == 0, result.message};
    }
    if (request.command == "feature.param.set") {
        const FeatureParamSetResult result = SetFeatureParamState(request.name, request.value);
        RefreshOverlaySnapshot();
        if (!result.ok) {
            logger_.Warn(std::string("feature_param_rejected:") + result.message);
            return {false, result.message};
        }
        if (result.applied) {
            logger_.Info(std::string("feature_param_set:") + result.message);
        } else {
            logger_.Warn(std::string("feature_param_set_inactive:") + result.message);
        }
        return {true, result.message};
    }
    if (request.command == "sponsor.status") {
        return {true, SponsorStatusPayload()};
    }
    if (request.command == "sponsor.activate") {
        const SponsorActivationState state = sponsor_activation_.Activate(request.name);
        const std::string payload = "{\"machineCode\":" + JsonString(state.machine_code)
            + ",\"active\":" + (state.active ? "true" : "false")
            + ",\"issuer\":" + JsonString(state.issuer)
            + ",\"message\":" + JsonString(state.message)
            + ",\"expiresAtUtc\":"
            + (state.expires_at_utc.empty() ? "null" : JsonString(state.expires_at_utc))
            + "}";
        if (state.active) {
            logger_.Info("sponsor_access_activated");
        }
        RefreshOverlaySnapshot();
        return {state.active, payload};
    }
    if (request.command == "unit.current") {
        if (!HasSponsorAccess()) {
            return {false, "sponsor_required"};
        }
        const std::string payload = UnitCurrentPayload();
        if (payload.empty() || !ExtractJsonBool(payload, "ok", false)) {
            return {false, payload.empty() ? "unit editor bridge is not available" : payload};
        }
        return {true, payload};
    }
    if (request.command == "unit.set") {
        if (!HasSponsorAccess()) {
            return {false, "sponsor_required"};
        }
        std::int32_t field_id = 0;
        try {
            field_id = static_cast<std::int32_t>(std::stoi(request.name));
        } catch (...) {
            return {false, "invalid unit field"};
        }
        const std::string payload = resource_state_.SetCurrentUnitField(field_id, request.value);
        RefreshOverlaySnapshot();
        if (payload.empty()) {
            return {false, "unit editor bridge is not available"};
        }
        const bool applied = ExtractJsonBool(payload, "applied", false);
        const std::string reason = ExtractJsonString(payload, "reason");
        return {applied, applied ? ("unit field applied: " + request.name) : ("unit field not applied: " + reason)};
    }
    if (request.command == "feature.toggle") {
        const std::string payload = SetManagedFeatureState(request.name, request.enabled);
        RefreshOverlaySnapshot();
        if (payload.empty()) {
            return {false, request.name + " managed feature bridge is not available"};
        }
        const bool applied = ExtractJsonBool(payload, "applied", false);
        const bool active = ExtractJsonBool(payload, "enabled", false);
        const std::string reason = ExtractJsonString(payload, "reason");
        if (!applied) {
            logger_.Warn(std::string("managed_feature_not_applied:") + request.name + ":" + reason);
            return {false, request.name + " not applied: " + reason};
        }
        logger_.Info(std::string("managed_feature_set:") + request.name);
        return {true, request.name + (active ? " enabled" : " disabled")};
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
        (void)RestoreManagedFeatures();
        RestoreHooks();
        overlay_.Hide();
        ScheduleShutdown();
        return {true, "trainer is unloading"};
    }
    return {false, "unknown overlay action"};
}

std::string RuntimeController::RestoreManagedFeatures() {
    const std::string payload = resource_state_.RestoreManagedFeatures();
    for (const auto& name : ManagedFeatureNames()) {
        managed_features_[name] = false;
    }
    if (!payload.empty() && ExtractJsonBool(payload, "restored", false)) {
        logger_.Info("managed_features_restored");
    }
    return payload;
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
