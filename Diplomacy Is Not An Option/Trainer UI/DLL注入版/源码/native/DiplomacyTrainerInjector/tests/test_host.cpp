#include <atomic>
#include <csignal>
#include <iostream>

#include <windows.h>

namespace {
std::atomic_bool g_running = true;

BOOL WINAPI ConsoleHandler(DWORD event) {
    if (event == CTRL_C_EVENT || event == CTRL_BREAK_EVENT || event == CTRL_CLOSE_EVENT) {
        g_running.store(false);
        return TRUE;
    }
    return FALSE;
}
}  // namespace

int main() {
    SetConsoleCtrlHandler(ConsoleHandler, TRUE);
    std::wcout << L"ready pid=" << GetCurrentProcessId() << L"\n";
    std::wcout.flush();
    while (g_running.load()) {
        Sleep(100);
    }
    return 0;
}
