#include "diplomacy/ipc_server.h"

#include <array>

namespace diplomacy {
namespace {

constexpr DWORD kClientRequestTimeoutMs = 1000;
constexpr DWORD kPipeBufferBytes = 65536;

}  // namespace

IpcServer::IpcServer(Logger& logger, IpcRequestHandler handler)
    : logger_(logger), handler_(std::move(handler)) {}

IpcServer::~IpcServer() {
    Stop();
}

bool IpcServer::Start(std::wstring pipe_name) {
    if (running_.load()) {
        return true;
    }
    pipe_name_ = std::move(pipe_name);
    stop_requested_.store(false);
    worker_ = std::thread([this] { ServerLoop(); });
    return true;
}

void IpcServer::Stop() {
    stop_requested_.store(true);
    NudgePipe();
    if (worker_.joinable() && worker_.get_id() != std::this_thread::get_id()) {
        worker_.join();
    }
}

bool IpcServer::IsRunning() const {
    return running_.load();
}

const std::wstring& IpcServer::PipeName() const {
    return pipe_name_;
}

void IpcServer::ServerLoop() {
    running_.store(true);
    logger_.Info("ipc_started");
    while (!stop_requested_.load()) {
        HANDLE pipe = CreateNamedPipeW(
            pipe_name_.c_str(),
            PIPE_ACCESS_DUPLEX,
            PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT,
            1,
            kPipeBufferBytes,
            kPipeBufferBytes,
            250,
            nullptr);

        if (pipe == INVALID_HANDLE_VALUE) {
            logger_.Error("CreateNamedPipeW failed");
            Sleep(250);
            continue;
        }

        const BOOL connected = ConnectNamedPipe(pipe, nullptr) ? TRUE : (GetLastError() == ERROR_PIPE_CONNECTED);
        if (connected && !stop_requested_.load()) {
            HandleClient(pipe);
        }
        DisconnectNamedPipe(pipe);
        CloseHandle(pipe);
    }
    logger_.Info("ipc_stopped");
    running_.store(false);
}

void IpcServer::HandleClient(HANDLE pipe) {
    std::array<char, 4096> buffer{};
    DWORD available = 0;
    const DWORD start = GetTickCount();
    while (!stop_requested_.load()) {
        if (!PeekNamedPipe(pipe, nullptr, 0, nullptr, &available, nullptr)) {
            return;
        }
        if (available > 0) {
            break;
        }
        if (GetTickCount() - start >= kClientRequestTimeoutMs) {
            logger_.Warn("ipc_client_request_timeout");
            return;
        }
        Sleep(10);
    }

    DWORD bytes_read = 0;
    if (!ReadFile(pipe, buffer.data(), static_cast<DWORD>(buffer.size() - 1), &bytes_read, nullptr) || bytes_read == 0) {
        return;
    }
    std::string request(buffer.data(), bytes_read);
    while (!request.empty() && (request.back() == '\n' || request.back() == '\r')) {
        request.pop_back();
    }
    const std::string response = handler_(request) + "\n";
    DWORD bytes_written = 0;
    WriteFile(pipe, response.data(), static_cast<DWORD>(response.size()), &bytes_written, nullptr);
}

void IpcServer::NudgePipe() {
    if (pipe_name_.empty()) {
        return;
    }
    HANDLE pipe = CreateFileW(
        pipe_name_.c_str(),
        GENERIC_READ | GENERIC_WRITE,
        0,
        nullptr,
        OPEN_EXISTING,
        0,
        nullptr);
    if (pipe != INVALID_HANDLE_VALUE) {
        CloseHandle(pipe);
    }
}

}  // namespace diplomacy
