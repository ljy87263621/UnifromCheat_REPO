#pragma once

#include <atomic>
#include <functional>
#include <string>
#include <thread>

#include <windows.h>

#include "diplomacy/logger.h"

namespace diplomacy {

using IpcRequestHandler = std::function<std::string(std::string_view)>;

class IpcServer {
public:
    IpcServer(Logger& logger, IpcRequestHandler handler);
    ~IpcServer();

    bool Start(std::wstring pipe_name);
    void Stop();
    bool IsRunning() const;
    const std::wstring& PipeName() const;

private:
    void ServerLoop();
    void HandleClient(HANDLE pipe);
    void NudgePipe();

    Logger& logger_;
    IpcRequestHandler handler_;
    std::wstring pipe_name_;
    std::atomic_bool stop_requested_{false};
    std::atomic_bool running_{false};
    std::thread worker_;
};

}  // namespace diplomacy
