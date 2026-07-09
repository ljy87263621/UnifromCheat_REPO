#include "diplomacy/runtime_controller.h"

#include <sstream>
#include <thread>

#include "diplomacy/feature_definition.h"
#include "diplomacy/generated/features.hpp"
#include "diplomacy/json_util.h"
#include "diplomacy/module_resolver.h"
#include "diplomacy/pattern_resolver.h"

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

}  // namespace

RuntimeController::RuntimeController()
    : ipc_(logger_, [this](std::string_view line) { return HandleRequest(line); }) {}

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
    const bool ok = ipc_.Start(BuildPipeName(pid_));
    if (ok) {
        logger_.Info("runtime_started");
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
    ipc_.Stop();
}

std::string RuntimeController::HandleRequest(std::string_view line) {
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
        return OkResponse(id, StatusPayload());
    }
    if (command == "logs.tail") {
        const auto after = static_cast<std::uint64_t>(ExtractJsonInt(line, "after", 0));
        return OkResponse(id, logger_.TailJson(after));
    }
    if (command == "resolve") {
        const std::string payload = ResolvePayload();
        if (!module_loaded_) {
            return ErrorResponse(id, "module_not_loaded", "lib_burst_generated.dll is not loaded in the current process");
        }
        return OkResponse(id, payload);
    }
    if (command == "hook.set") {
        return ErrorResponse(id, "phase_gate_locked", "Hook installation is locked until resolver and hook harness gates pass");
    }
    if (command == "resource.read") {
        return ErrorResponse(id, "resource_state_unresolved", "ResourceState is not available in the runtime skeleton");
    }
    if (command == "resource.write") {
        return ErrorResponse(id, "write_rejected", "Resource writes are locked until Phase 7 and require user confirmation");
    }
    if (command == "shutdown") {
        logger_.Info("shutdown_command_accepted");
        ScheduleShutdown();
        return OkResponse(id, "{\"restored\":true,\"active\":" + BuildInactiveHookMapJson() + "}");
    }
    return ErrorResponse(id, "invalid_request", "unknown command: " + command);
}

const std::wstring& RuntimeController::PipeName() const {
    return ipc_.PipeName();
}

Logger& RuntimeController::GetLogger() {
    return logger_;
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
    return "{\"loaded\":false,\"module\":"
        + JsonString(generated::kModuleName)
        + ",\"moduleBase\":"
        + (module_loaded_ ? std::to_string(module_base_) : "null")
        + ",\"resolved\":"
        + ResolvedMapJson()
        + ",\"active\":"
        + BuildInactiveHookMapJson()
        + ",\"resourceStateReady\":false,\"phase\":\"resolver_ready\"}";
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
