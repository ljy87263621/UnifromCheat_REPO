#pragma once

#include <atomic>
#include <map>
#include <string>

#include <windows.h>

#include "diplomacy/ipc_server.h"
#include "diplomacy/logger.h"
#include "diplomacy/pattern_resolver.h"

namespace diplomacy {

class RuntimeController {
public:
    RuntimeController();
    ~RuntimeController();

    bool Start(HMODULE module, bool self_unload);
    void Stop();
    std::string HandleRequest(std::string_view line);

    const std::wstring& PipeName() const;
    Logger& GetLogger();

private:
    std::string OkResponse(std::string_view id, std::string payload) const;
    std::string ErrorResponse(std::string_view id, std::string_view code, std::string_view message) const;
    std::string HealthPayload() const;
    std::string StatusPayload() const;
    std::string ResolvePayload();
    std::string ResolvedMapJson() const;
    void ScheduleShutdown();

    HMODULE module_ = nullptr;
    bool self_unload_ = false;
    DWORD pid_ = 0;
    std::atomic_bool started_{false};
    std::atomic_bool shutdown_scheduled_{false};
    bool module_loaded_ = false;
    std::uintptr_t module_base_ = 0;
    std::map<std::string, ResolvedFeature> resolved_;
    Logger logger_;
    IpcServer ipc_;
};

}  // namespace diplomacy
