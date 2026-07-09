#include <windows.h>

#include "diplomacy/runtime_controller.h"

namespace {

diplomacy::RuntimeController g_controller;

DWORD WINAPI InitializeRuntimeThread(LPVOID parameter) {
    const auto module = static_cast<HMODULE>(parameter);
    g_controller.Start(module, true);
    return 0;
}

}  // namespace

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    switch (reason) {
        case DLL_PROCESS_ATTACH: {
            DisableThreadLibraryCalls(module);
            HANDLE thread = CreateThread(nullptr, 0, InitializeRuntimeThread, module, 0, nullptr);
            if (thread != nullptr) {
                CloseHandle(thread);
            }
            break;
        }
        case DLL_PROCESS_DETACH:
            g_controller.Stop();
            break;
        default:
            break;
    }
    return TRUE;
}
