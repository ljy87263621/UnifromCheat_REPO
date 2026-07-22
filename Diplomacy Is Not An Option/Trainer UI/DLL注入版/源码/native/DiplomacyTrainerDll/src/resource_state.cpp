#include "diplomacy/resource_state.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <iterator>
#include <limits>
#include <mutex>
#include <sstream>
#include <vector>

#include <windows.h>

#include "diplomacy/embedded_bridge.h"
#include "diplomacy/json_util.h"

namespace diplomacy {
namespace {

constexpr std::string_view kResourceStateFeature = "resource_state";
constexpr std::size_t kResourceStateByteSize = 7 * sizeof(std::int32_t);
constexpr std::int32_t kMaxResourceValue = 2'000'000'000;
constexpr std::uintptr_t kMaxFallbackRegionScanSize = 0x400000;
constexpr std::uintptr_t kPreferredResourceStateRegionSize = 0x100000;
constexpr std::uintptr_t kMaxCapturedRegionScanSize = 0x20000000;
constexpr std::uintptr_t kCapturedAllocationHeadScanSize = 0x1000000;
constexpr std::uintptr_t kCapturedAddressScanRadius = 0x400000;
constexpr const char* kSourceNone = "none";
constexpr const char* kSourceCapture = "capture";
constexpr const char* kSourceMonoStatic = "mono_static";
constexpr const char* kSourceManagedBridge = "managed_bridge";
constexpr const char* kSourceCapturedAddress = "captured_address";
constexpr const char* kSourceCapturedRegionScan = "captured_region_scan";
constexpr const char* kSourceFallbackRegionScan = "fallback_region_scan";
constexpr const char* kManagedBridgeDllNames[] = {
    "DiplomacyTrainerManagedBridgeRuntimeV5.dll",
    "DiplomacyTrainerManagedBridgeRuntimeV4.dll",
    "DiplomacyTrainerManagedBridgeRuntimeV3.dll",
    "DiplomacyTrainerManagedBridgeRuntimeV2.dll",
    "DiplomacyTrainerManagedBridgeRuntime.dll",
    "DiplomacyTrainerManagedBridge.dll",
};
constexpr const char* kManagedBridgeNamespace = "DiplomacyTrainer.ManagedBridge";
constexpr const char* kManagedBridgeClass = "ResourceBridge";
constexpr std::int32_t kManagedBridgeError = std::numeric_limits<std::int32_t>::min();
constexpr UINT kManagedBridgeInvokeMessage = WM_APP + 0x310;
constexpr double kManagedBridgeValueScale = 1000.0;

using MonoDomain = void;
using MonoThread = void;
using MonoAssembly = void;
using MonoImage = void;
using MonoClass = void;
using MonoClassField = void;
using MonoMethod = void;
using MonoObject = void;
using MonoVTable = void;

using MonoGetRootDomain = MonoDomain*(__cdecl*)();
using MonoDomainGet = MonoDomain*(__cdecl*)();
using MonoThreadAttach = MonoThread*(__cdecl*)(MonoDomain*);
using MonoAssemblyForeach = void(__cdecl*)(void(__cdecl*)(MonoAssembly*, void*), void*);
using MonoAssemblyGetImage = MonoImage*(__cdecl*)(MonoAssembly*);
using MonoClassFromName = MonoClass*(__cdecl*)(MonoImage*, const char*, const char*);
using MonoClassGetFields = MonoClassField*(__cdecl*)(MonoClass*, void**);
using MonoFieldGetName = const char*(__cdecl*)(MonoClassField*);
using MonoFieldGetOffset = int(__cdecl*)(MonoClassField*);
using MonoFieldStaticSetValue = void(__cdecl*)(MonoVTable*, MonoClassField*, void*);
using MonoClassVTable = MonoVTable*(__cdecl*)(MonoDomain*, MonoClass*);
using MonoVTableGetStaticFieldData = void*(__cdecl*)(MonoVTable*);
using MonoDomainAssemblyOpen = MonoAssembly*(__cdecl*)(MonoDomain*, const char*);
using MonoClassGetMethodFromName = MonoMethod*(__cdecl*)(MonoClass*, const char*, int);
using MonoRuntimeInvoke = MonoObject*(__cdecl*)(MonoMethod*, void*, void**, MonoObject**);
using MonoObjectUnbox = void*(__cdecl*)(MonoObject*);
using MonoObjectToString = MonoObject*(__cdecl*)(MonoObject*, MonoObject**);
using MonoStringToUtf8 = char*(__cdecl*)(MonoObject*);
using MonoFree = void(__cdecl*)(void*);

struct MonoApi {
    HMODULE module = nullptr;
    MonoGetRootDomain get_root_domain = nullptr;
    MonoDomainGet domain_get = nullptr;
    MonoThreadAttach thread_attach = nullptr;
    MonoAssemblyForeach assembly_foreach = nullptr;
    MonoAssemblyGetImage assembly_get_image = nullptr;
    MonoClassFromName class_from_name = nullptr;
    MonoClassGetFields class_get_fields = nullptr;
    MonoFieldGetName field_get_name = nullptr;
    MonoFieldGetOffset field_get_offset = nullptr;
    MonoFieldStaticSetValue field_static_set_value = nullptr;
    MonoClassVTable class_vtable = nullptr;
    MonoVTableGetStaticFieldData vtable_get_static_field_data = nullptr;
    MonoDomainAssemblyOpen domain_assembly_open = nullptr;
    MonoClassGetMethodFromName class_get_method_from_name = nullptr;
    MonoRuntimeInvoke runtime_invoke = nullptr;
    MonoObjectUnbox object_unbox = nullptr;
    MonoObjectToString object_to_string = nullptr;
    MonoStringToUtf8 string_to_utf8 = nullptr;
    MonoFree free = nullptr;

    bool IsStaticFieldReady() const {
        return module != nullptr
            && get_root_domain != nullptr
            && thread_attach != nullptr
            && assembly_foreach != nullptr
            && assembly_get_image != nullptr
            && class_from_name != nullptr
            && class_get_fields != nullptr
            && field_get_name != nullptr
            && field_get_offset != nullptr
            && field_static_set_value != nullptr
            && class_vtable != nullptr
            && vtable_get_static_field_data != nullptr;
    }

    bool IsInvocationReady() const {
        return module != nullptr
            && get_root_domain != nullptr
            && thread_attach != nullptr
            && assembly_get_image != nullptr
            && class_from_name != nullptr
            && domain_assembly_open != nullptr
            && class_get_method_from_name != nullptr
            && runtime_invoke != nullptr
            && object_unbox != nullptr;
    }

    bool IsStringInvocationReady() const {
        return IsInvocationReady() && string_to_utf8 != nullptr;
    }
};

using ManagedBridgeDispatchCallback = bool (*)(void*);

struct ManagedBridgeDispatchRequest {
    ManagedBridgeDispatchCallback callback = nullptr;
    void* context = nullptr;
    bool result = false;
};

std::mutex g_managed_dispatch_mutex;
HWND g_managed_dispatch_window = nullptr;
WNDPROC g_managed_dispatch_original_proc = nullptr;
DWORD g_managed_dispatch_thread_id = 0;

LRESULT CALLBACK ManagedBridgeDispatcherWindowProc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) {
    if (message == kManagedBridgeInvokeMessage) {
        auto* request = reinterpret_cast<ManagedBridgeDispatchRequest*>(lparam);
        if (request == nullptr || request->callback == nullptr) {
            return 0;
        }
        request->result = request->callback(request->context);
        return request->result ? 1 : 0;
    }

    WNDPROC original = g_managed_dispatch_original_proc;
    return original != nullptr
        ? CallWindowProcW(original, hwnd, message, wparam, lparam)
        : DefWindowProcW(hwnd, message, wparam, lparam);
}

HWND FindManagedBridgeDispatchWindow() {
    struct SearchState {
        DWORD pid = 0;
        HWND preferred = nullptr;
        HWND fallback = nullptr;
    } state{GetCurrentProcessId(), nullptr, nullptr};

    EnumWindows(
        [](HWND hwnd, LPARAM lparam) -> BOOL {
            auto* search = reinterpret_cast<SearchState*>(lparam);
            DWORD window_pid = 0;
            GetWindowThreadProcessId(hwnd, &window_pid);
            if (window_pid != search->pid || !IsWindowVisible(hwnd) || GetWindow(hwnd, GW_OWNER) != nullptr) {
                return TRUE;
            }

            wchar_t class_name[128] = {};
            GetClassNameW(hwnd, class_name, static_cast<int>(std::size(class_name)));
            if (std::wstring_view(class_name).starts_with(L"DiplomacyTrainerOverlayWindow")) {
                return TRUE;
            }

            wchar_t title[256] = {};
            GetWindowTextW(hwnd, title, static_cast<int>(std::size(title)));
            if (std::wstring_view(title).find(L"Diplomacy is Not an Option") != std::wstring_view::npos) {
                search->preferred = hwnd;
                return FALSE;
            }
            if (search->fallback == nullptr && std::wstring_view(class_name).find(L"UnityWndClass") != std::wstring_view::npos) {
                search->fallback = hwnd;
            }
            return TRUE;
        },
        reinterpret_cast<LPARAM>(&state));
    return state.preferred != nullptr ? state.preferred : state.fallback;
}

bool EnsureManagedBridgeDispatcher() {
    std::lock_guard lock(g_managed_dispatch_mutex);
    if (g_managed_dispatch_window != nullptr
        && IsWindow(g_managed_dispatch_window)
        && g_managed_dispatch_original_proc != nullptr) {
        return true;
    }

    HWND window = FindManagedBridgeDispatchWindow();
    if (window == nullptr) {
        return false;
    }

    SetLastError(0);
    WNDPROC original = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(
        window,
        GWLP_WNDPROC,
        reinterpret_cast<LONG_PTR>(&ManagedBridgeDispatcherWindowProc)));
    if (original == nullptr && GetLastError() != 0) {
        return false;
    }

    g_managed_dispatch_window = window;
    g_managed_dispatch_original_proc = original;
    g_managed_dispatch_thread_id = GetWindowThreadProcessId(window, nullptr);
    return true;
}

bool DispatchManagedBridgeCall(ManagedBridgeDispatchCallback callback, void* context) {
    if (callback == nullptr || !EnsureManagedBridgeDispatcher()) {
        return false;
    }

    if (GetCurrentThreadId() == g_managed_dispatch_thread_id) {
        return callback(context);
    }

    auto* request = new ManagedBridgeDispatchRequest{callback, context, false};
    DWORD_PTR message_result = 0;
    const LRESULT sent = SendMessageTimeoutW(
        g_managed_dispatch_window,
        kManagedBridgeInvokeMessage,
        0,
        reinterpret_cast<LPARAM>(request),
        SMTO_ABORTIFHUNG | SMTO_BLOCK,
        5000,
        &message_result);
    if (sent == 0) {
        delete request;
        return false;
    }

    const bool result = request->result;
    delete request;
    return result;
}

void ShutdownManagedBridgeDispatcherInternal() {
    std::lock_guard lock(g_managed_dispatch_mutex);
    if (g_managed_dispatch_window != nullptr
        && IsWindow(g_managed_dispatch_window)
        && g_managed_dispatch_original_proc != nullptr) {
        SetWindowLongPtrW(
            g_managed_dispatch_window,
            GWLP_WNDPROC,
            reinterpret_cast<LONG_PTR>(g_managed_dispatch_original_proc));
    }
    g_managed_dispatch_window = nullptr;
    g_managed_dispatch_original_proc = nullptr;
    g_managed_dispatch_thread_id = 0;
}

template <typename T>
T LoadMonoProc(HMODULE module, const char* name) {
    return reinterpret_cast<T>(GetProcAddress(module, name));
}

MonoApi LoadMonoApi() {
    MonoApi api;
    api.module = GetModuleHandleW(L"mono-2.0-bdwgc.dll");
    if (api.module == nullptr) {
        api.module = GetModuleHandleW(L"mono.dll");
    }
    if (api.module == nullptr) {
        return api;
    }

    api.get_root_domain = LoadMonoProc<MonoGetRootDomain>(api.module, "mono_get_root_domain");
    api.domain_get = LoadMonoProc<MonoDomainGet>(api.module, "mono_domain_get");
    api.thread_attach = LoadMonoProc<MonoThreadAttach>(api.module, "mono_thread_attach");
    api.assembly_foreach = LoadMonoProc<MonoAssemblyForeach>(api.module, "mono_assembly_foreach");
    api.assembly_get_image = LoadMonoProc<MonoAssemblyGetImage>(api.module, "mono_assembly_get_image");
    api.class_from_name = LoadMonoProc<MonoClassFromName>(api.module, "mono_class_from_name");
    api.class_get_fields = LoadMonoProc<MonoClassGetFields>(api.module, "mono_class_get_fields");
    api.field_get_name = LoadMonoProc<MonoFieldGetName>(api.module, "mono_field_get_name");
    api.field_get_offset = LoadMonoProc<MonoFieldGetOffset>(api.module, "mono_field_get_offset");
    api.field_static_set_value = LoadMonoProc<MonoFieldStaticSetValue>(api.module, "mono_field_static_set_value");
    api.class_vtable = LoadMonoProc<MonoClassVTable>(api.module, "mono_class_vtable");
    api.vtable_get_static_field_data = LoadMonoProc<MonoVTableGetStaticFieldData>(api.module, "mono_vtable_get_static_field_data");
    api.domain_assembly_open = LoadMonoProc<MonoDomainAssemblyOpen>(api.module, "mono_domain_assembly_open");
    api.class_get_method_from_name = LoadMonoProc<MonoClassGetMethodFromName>(api.module, "mono_class_get_method_from_name");
    api.runtime_invoke = LoadMonoProc<MonoRuntimeInvoke>(api.module, "mono_runtime_invoke");
    api.object_unbox = LoadMonoProc<MonoObjectUnbox>(api.module, "mono_object_unbox");
    api.object_to_string = LoadMonoProc<MonoObjectToString>(api.module, "mono_object_to_string");
    api.string_to_utf8 = LoadMonoProc<MonoStringToUtf8>(api.module, "mono_string_to_utf8");
    api.free = LoadMonoProc<MonoFree>(api.module, "mono_free");
    return api;
}

struct GameStateClassSearch {
    const MonoApi* api = nullptr;
    MonoClass* klass = nullptr;
};

void __cdecl FindGameStateClass(MonoAssembly* assembly, void* user_data) {
    auto* search = static_cast<GameStateClassSearch*>(user_data);
    if (search == nullptr || search->api == nullptr || search->klass != nullptr || assembly == nullptr) {
        return;
    }
    MonoImage* image = search->api->assembly_get_image(assembly);
    if (image == nullptr) {
        return;
    }
    search->klass = search->api->class_from_name(image, "Systems.GameStateSystems", "GameState");
}

struct MonoResourceStateLocation {
    MonoVTable* vtable = nullptr;
    MonoClassField* field = nullptr;
    std::uintptr_t address = 0;
};

bool FindMonoResourceStateLocation(const MonoApi& api, MonoResourceStateLocation& location) {
    if (!api.IsStaticFieldReady()) {
        return false;
    }

    MonoDomain* domain = api.domain_get != nullptr ? api.domain_get() : nullptr;
    if (domain == nullptr) {
        domain = api.get_root_domain();
    }
    if (domain == nullptr || api.thread_attach(domain) == nullptr) {
        return false;
    }

    GameStateClassSearch search;
    search.api = &api;
    api.assembly_foreach(&FindGameStateClass, &search);
    if (search.klass == nullptr) {
        return false;
    }

    MonoClassField* resource_state_field = nullptr;
    void* iterator = nullptr;
    while (MonoClassField* field = api.class_get_fields(search.klass, &iterator)) {
        const char* name = api.field_get_name(field);
        if (name != nullptr && std::strcmp(name, "ResourceState") == 0) {
            resource_state_field = field;
            break;
        }
    }
    if (resource_state_field == nullptr) {
        return false;
    }

    const int offset = api.field_get_offset(resource_state_field);
    if (offset < 0) {
        return false;
    }

    MonoVTable* vtable = api.class_vtable(domain, search.klass);
    if (vtable == nullptr) {
        return false;
    }
    auto* static_fields = static_cast<std::uint8_t*>(api.vtable_get_static_field_data(vtable));
    if (static_fields == nullptr) {
        return false;
    }

    location.vtable = vtable;
    location.field = resource_state_field;
    location.address = reinterpret_cast<std::uintptr_t>(static_fields + offset);
    return true;
}

struct ScanPattern {
    std::vector<std::uint8_t> bytes;
    std::intptr_t base_delta = 0;
};

bool IsReadableProtect(DWORD protect) {
    if ((protect & PAGE_GUARD) != 0 || (protect & PAGE_NOACCESS) != 0) {
        return false;
    }
    const DWORD access = protect & 0xFF;
    return access == PAGE_READONLY
        || access == PAGE_READWRITE
        || access == PAGE_WRITECOPY
        || access == PAGE_EXECUTE_READ
        || access == PAGE_EXECUTE_READWRITE
        || access == PAGE_EXECUTE_WRITECOPY;
}

bool IsPlausibleResourceValue(std::int32_t value) {
    return value >= 0 && value <= kMaxResourceValue;
}

void AppendInt32(std::vector<std::uint8_t>& bytes, std::int32_t value) {
    const auto* raw = reinterpret_cast<const std::uint8_t*>(&value);
    bytes.insert(bytes.end(), raw, raw + sizeof(value));
}

void AddPattern(
    std::vector<ScanPattern>& patterns,
    const std::map<std::string, std::int32_t>& known,
    std::initializer_list<const char*> names,
    std::intptr_t base_delta) {
    ScanPattern pattern;
    pattern.base_delta = base_delta;
    for (const char* name : names) {
        const auto found = known.find(name);
        if (found == known.end()) {
            return;
        }
        AppendInt32(pattern.bytes, found->second);
    }
    patterns.push_back(std::move(pattern));
}

std::vector<ScanPattern> BuildScanPatterns(const std::map<std::string, std::int32_t>& known) {
    std::vector<ScanPattern> patterns;
    AddPattern(patterns, known, {"wood", "stone", "iron"}, -0x08);
    AddPattern(patterns, known, {"wood", "stone"}, -0x08);
    AddPattern(patterns, known, {"stone", "iron"}, -0x0C);
    return patterns;
}

bool ResourceStateOffsetForCapturedResource(std::string_view resource_id, std::uintptr_t& offset) {
    if (resource_id == "food") {
        offset = 0x00;
        return true;
    }
    if (resource_id == "wood") {
        offset = 0x08;
        return true;
    }
    if (resource_id == "stone") {
        offset = 0x0C;
        return true;
    }
    if (resource_id == "iron") {
        offset = 0x10;
        return true;
    }
    return false;
}

std::uintptr_t SaturatingAdd(std::uintptr_t value, std::uintptr_t delta) {
    if (value > std::numeric_limits<std::uintptr_t>::max() - delta) {
        return std::numeric_limits<std::uintptr_t>::max();
    }
    return value + delta;
}

bool IsReadableRange(std::uintptr_t address, std::uintptr_t size) {
    if (address == 0 || size == 0 || SaturatingAdd(address, size) <= address) {
        return false;
    }
    MEMORY_BASIC_INFORMATION info{};
    if (VirtualQuery(reinterpret_cast<const void*>(address), &info, sizeof(info)) != sizeof(info)) {
        return false;
    }
    if (info.State != MEM_COMMIT || !IsReadableProtect(info.Protect)) {
        return false;
    }
    const auto region_base = reinterpret_cast<std::uintptr_t>(info.BaseAddress);
    const std::uintptr_t region_end = SaturatingAdd(region_base, static_cast<std::uintptr_t>(info.RegionSize));
    const std::uintptr_t requested_end = SaturatingAdd(address, size);
    return address >= region_base && requested_end <= region_end;
}

void AddClippedScanRange(
    std::vector<std::pair<std::uintptr_t, std::uintptr_t>>& ranges,
    std::uintptr_t region_base,
    std::uintptr_t region_end,
    std::uintptr_t requested_start,
    std::uintptr_t requested_end) {
    if (requested_end <= requested_start || region_end <= region_base) {
        return;
    }
    std::uintptr_t start = std::max(region_base, requested_start);
    const std::uintptr_t aligned_start = start & ~(static_cast<std::uintptr_t>(sizeof(std::int32_t)) - 1);
    if (aligned_start >= region_base) {
        start = aligned_start;
    }
    const std::uintptr_t end = std::min(region_end, requested_end);
    if (end <= start || end - start < kResourceStateByteSize) {
        return;
    }
    ranges.emplace_back(start, end - start);
}

void MergeScanRanges(std::vector<std::pair<std::uintptr_t, std::uintptr_t>>& ranges) {
    if (ranges.empty()) {
        return;
    }
    std::sort(ranges.begin(), ranges.end());
    std::vector<std::pair<std::uintptr_t, std::uintptr_t>> merged;
    for (const auto& [base, size] : ranges) {
        if (merged.empty()) {
            merged.push_back({base, size});
            continue;
        }
        auto& [last_base, last_size] = merged.back();
        const std::uintptr_t last_end = last_base + last_size;
        const std::uintptr_t end = base + size;
        if (base <= last_end) {
            last_size = std::max(last_end, end) - last_base;
        } else {
            merged.push_back({base, size});
        }
    }
    ranges = std::move(merged);
}

std::string KnownSignature(const std::map<std::string, std::int32_t>& known) {
    std::ostringstream out;
    for (const auto& [name, value] : known) {
        out << name << '=' << value << ';';
    }
    return out.str();
}

std::string DirectoryName(const char* path) {
    if (path == nullptr || path[0] == '\0') {
        return {};
    }
    std::string value(path);
    const std::size_t slash = value.find_last_of("\\/");
    if (slash == std::string::npos) {
        return {};
    }
    return value.substr(0, slash);
}

std::string ModuleDirectory() {
    HMODULE module = nullptr;
    const DWORD flags = GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT;
    if (!GetModuleHandleExW(flags, reinterpret_cast<LPCWSTR>(&ModuleDirectory), &module) || module == nullptr) {
        return {};
    }

    wchar_t path[MAX_PATH] = {};
    const DWORD length = GetModuleFileNameW(module, path, MAX_PATH);
    if (length == 0 || length >= MAX_PATH) {
        return {};
    }

    char utf8[MAX_PATH * 4] = {};
    const int converted = WideCharToMultiByte(CP_UTF8, 0, path, -1, utf8, static_cast<int>(sizeof(utf8)), nullptr, nullptr);
    return converted > 0 ? DirectoryName(utf8) : std::string{};
}

std::string ProcessDirectory() {
    wchar_t path[MAX_PATH] = {};
    const DWORD length = GetModuleFileNameW(nullptr, path, MAX_PATH);
    if (length == 0 || length >= MAX_PATH) {
        return {};
    }

    char utf8[MAX_PATH * 4] = {};
    const int converted = WideCharToMultiByte(CP_UTF8, 0, path, -1, utf8, static_cast<int>(sizeof(utf8)), nullptr, nullptr);
    return converted > 0 ? DirectoryName(utf8) : std::string{};
}

std::vector<std::string> ManagedBridgeCandidatePaths() {
    std::vector<std::string> paths;
    if (const std::string embedded = EnsureEmbeddedManagedBridgeRuntime(); !embedded.empty()) {
        paths.push_back(embedded);
    }
    for (const char* name : kManagedBridgeDllNames) {
        if (const std::string module_dir = ModuleDirectory(); !module_dir.empty()) {
            paths.push_back(module_dir + "\\" + name);
        }
        if (const std::string process_dir = ProcessDirectory(); !process_dir.empty()) {
            paths.push_back(process_dir + "\\" + name);
        }
        paths.push_back(name);
    }
    return paths;
}

std::string ManagedBridgeDebugErrorJson(
    const char* method_name,
    std::string_view stage,
    const MonoApi& api,
    const std::vector<std::string>& paths = {},
    std::string_view detail = {}) {
    std::ostringstream out;
    out << "{\"ok\":false"
        << ",\"nativeStage\":" << JsonString(stage)
        << ",\"method\":" << JsonString(method_name)
        << ",\"mono\":{"
        << "\"module\":" << (api.module != nullptr ? "true" : "false")
        << ",\"getRootDomain\":" << (api.get_root_domain != nullptr ? "true" : "false")
        << ",\"domainGet\":" << (api.domain_get != nullptr ? "true" : "false")
        << ",\"threadAttach\":" << (api.thread_attach != nullptr ? "true" : "false")
        << ",\"assemblyGetImage\":" << (api.assembly_get_image != nullptr ? "true" : "false")
        << ",\"classFromName\":" << (api.class_from_name != nullptr ? "true" : "false")
        << ",\"domainAssemblyOpen\":" << (api.domain_assembly_open != nullptr ? "true" : "false")
        << ",\"classGetMethodFromName\":" << (api.class_get_method_from_name != nullptr ? "true" : "false")
        << ",\"runtimeInvoke\":" << (api.runtime_invoke != nullptr ? "true" : "false")
        << ",\"objectUnbox\":" << (api.object_unbox != nullptr ? "true" : "false")
        << ",\"objectToString\":" << (api.object_to_string != nullptr ? "true" : "false")
        << ",\"stringToUtf8\":" << (api.string_to_utf8 != nullptr ? "true" : "false")
        << ",\"free\":" << (api.free != nullptr ? "true" : "false")
        << "}";
    if (!detail.empty()) {
        out << ",\"detail\":" << JsonString(detail);
    }
    if (!paths.empty()) {
        out << ",\"candidatePaths\":[";
        for (std::size_t index = 0; index < paths.size(); ++index) {
            if (index != 0) {
                out << ',';
            }
            out << JsonString(paths[index]);
        }
        out << "]";
    }
    out << "}";
    return out.str();
}

std::string MonoObjectToUtf8String(const MonoApi& api, MonoObject* object) {
    if (object == nullptr || api.object_to_string == nullptr || api.string_to_utf8 == nullptr) {
        return {};
    }
    MonoObject* string_exception = nullptr;
    MonoObject* text_object = api.object_to_string(object, &string_exception);
    if (text_object == nullptr || string_exception != nullptr) {
        return {};
    }
    char* utf8 = api.string_to_utf8(text_object);
    if (utf8 == nullptr) {
        return {};
    }
    std::string text = utf8;
    if (api.free != nullptr) {
        api.free(utf8);
    }
    return text;
}

MonoDomain* AttachMonoDomain(const MonoApi& api) {
    MonoDomain* domain = api.domain_get != nullptr ? api.domain_get() : nullptr;
    if (domain == nullptr && api.get_root_domain != nullptr) {
        domain = api.get_root_domain();
    }
    if (domain == nullptr || api.thread_attach(domain) == nullptr) {
        return nullptr;
    }
    return domain;
}

bool InvokeManagedBridgeOnGameThread(const char* method_name, std::int32_t resource_type, std::int32_t requested_value, std::int32_t& returned_value) {
    const MonoApi api = LoadMonoApi();
    if (!api.IsInvocationReady()) {
        return false;
    }

    MonoDomain* domain = AttachMonoDomain(api);
    if (domain == nullptr) {
        return false;
    }

    MonoAssembly* assembly = nullptr;
    for (const std::string& path : ManagedBridgeCandidatePaths()) {
        assembly = api.domain_assembly_open(domain, path.c_str());
        if (assembly != nullptr) {
            break;
        }
    }
    if (assembly == nullptr) {
        return false;
    }

    MonoImage* image = api.assembly_get_image(assembly);
    if (image == nullptr) {
        return false;
    }
    MonoClass* klass = api.class_from_name(image, kManagedBridgeNamespace, kManagedBridgeClass);
    if (klass == nullptr) {
        return false;
    }
    MonoMethod* method = api.class_get_method_from_name(klass, method_name, 2);
    if (method == nullptr) {
        return false;
    }

    void* args[2] = {&resource_type, &requested_value};
    MonoObject* exception = nullptr;
    MonoObject* result = api.runtime_invoke(method, nullptr, args, &exception);
    if (exception != nullptr || result == nullptr) {
        return false;
    }

    auto* unboxed = static_cast<std::int32_t*>(api.object_unbox(result));
    if (unboxed == nullptr || *unboxed == kManagedBridgeError) {
        return false;
    }
    returned_value = *unboxed;
    return true;
}

struct ManagedBridgeIntCall {
    const char* method_name = nullptr;
    std::int32_t resource_type = 0;
    std::int32_t requested_value = 0;
    std::int32_t returned_value = 0;
};

bool InvokeManagedBridgeIntCallback(void* context) {
    auto* call = static_cast<ManagedBridgeIntCall*>(context);
    return call != nullptr && InvokeManagedBridgeOnGameThread(
        call->method_name,
        call->resource_type,
        call->requested_value,
        call->returned_value);
}

bool InvokeManagedBridge(const char* method_name, std::int32_t resource_type, std::int32_t requested_value, std::int32_t& returned_value) {
    ManagedBridgeIntCall call{method_name, resource_type, requested_value, 0};
    if (!DispatchManagedBridgeCall(&InvokeManagedBridgeIntCallback, &call)) {
        return false;
    }
    returned_value = call.returned_value;
    return true;
}

bool InvokeManagedBridgeJsonOnGameThread(const char* method_name, std::int32_t resource_type, std::int32_t requested_value, std::string& json) {
    const MonoApi api = LoadMonoApi();
    if (!api.IsInvocationReady()) {
        json = ManagedBridgeDebugErrorJson(method_name, "mono_invocation_api_missing", api);
        return true;
    }
    if (api.string_to_utf8 == nullptr) {
        json = ManagedBridgeDebugErrorJson(method_name, "mono_string_to_utf8_missing", api);
        return true;
    }

    MonoDomain* domain = AttachMonoDomain(api);
    if (domain == nullptr) {
        json = ManagedBridgeDebugErrorJson(method_name, "domain_attach_failed", api);
        return true;
    }

    MonoAssembly* assembly = nullptr;
    const std::vector<std::string> paths = ManagedBridgeCandidatePaths();
    for (const std::string& path : paths) {
        assembly = api.domain_assembly_open(domain, path.c_str());
        if (assembly != nullptr) {
            break;
        }
    }
    if (assembly == nullptr) {
        json = ManagedBridgeDebugErrorJson(method_name, "assembly_open_failed", api, paths);
        return true;
    }

    MonoImage* image = api.assembly_get_image(assembly);
    if (image == nullptr) {
        json = ManagedBridgeDebugErrorJson(method_name, "assembly_image_failed", api, paths);
        return true;
    }
    MonoClass* klass = api.class_from_name(image, kManagedBridgeNamespace, kManagedBridgeClass);
    if (klass == nullptr) {
        json = ManagedBridgeDebugErrorJson(method_name, "class_not_found", api, paths);
        return true;
    }
    MonoMethod* method = api.class_get_method_from_name(klass, method_name, 2);
    if (method == nullptr) {
        json = ManagedBridgeDebugErrorJson(method_name, "method_not_found", api, paths);
        return true;
    }

    void* args[2] = {&resource_type, &requested_value};
    MonoObject* exception = nullptr;
    MonoObject* result = api.runtime_invoke(method, nullptr, args, &exception);
    if (exception != nullptr || result == nullptr) {
        json = ManagedBridgeDebugErrorJson(
            method_name,
            exception != nullptr ? "managed_exception" : "managed_null_result",
            api,
            paths,
            MonoObjectToUtf8String(api, exception));
        return true;
    }

    char* utf8 = api.string_to_utf8(result);
    if (utf8 == nullptr) {
        json = ManagedBridgeDebugErrorJson(method_name, "string_conversion_failed", api, paths);
        return true;
    }
    json = utf8;
    if (api.free != nullptr) {
        api.free(utf8);
    }
    return !json.empty();
}

struct ManagedBridgeJsonCall {
    const char* method_name = nullptr;
    std::int32_t resource_type = 0;
    std::int32_t requested_value = 0;
    std::string json;
};

bool InvokeManagedBridgeJsonCallback(void* context) {
    auto* call = static_cast<ManagedBridgeJsonCall*>(context);
    return call != nullptr && InvokeManagedBridgeJsonOnGameThread(
        call->method_name,
        call->resource_type,
        call->requested_value,
        call->json);
}

bool InvokeManagedBridgeJson(const char* method_name, std::int32_t resource_type, std::int32_t requested_value, std::string& json) {
    ManagedBridgeJsonCall call{method_name, resource_type, requested_value, {}};
    if (!DispatchManagedBridgeCall(&InvokeManagedBridgeJsonCallback, &call)) {
        const MonoApi api = LoadMonoApi();
        json = ManagedBridgeDebugErrorJson(method_name, "game_thread_dispatch_failed", api);
        return true;
    }
    json = std::move(call.json);
    return !json.empty();
}

bool ResourceTypeForManagedBridge(std::string_view resource_id, std::int32_t& type) {
    if (resource_id == "coin") {
        type = 4;
        return true;
    }
    if (resource_id == "soul") {
        type = 5;
        return true;
    }
    return false;
}

bool ManagedFeatureIdForBridge(std::string_view feature_id, std::int32_t& type) {
    if (feature_id == "instant_build") {
        type = 1;
        return true;
    }
    if (feature_id == "instant_train") {
        type = 2;
        return true;
    }
    if (feature_id == "free_build_train") {
        type = 3;
        return true;
    }
    if (feature_id == "sandbox_mode") {
        type = 4;
        return true;
    }
    return false;
}

bool ManagedParamIdForBridge(std::string_view param_id, std::int32_t& type) {
    if (param_id == "resource_gain_multiplier") {
        type = 1;
        return true;
    }
    if (param_id == "research_speed_multiplier") {
        type = 2;
        return true;
    }
    if (param_id == "resource_capacity_multiplier") {
        type = 3;
        return true;
    }
    return false;
}

std::int32_t ScaleManagedBridgeValue(double value) {
    if (value < static_cast<double>(std::numeric_limits<std::int32_t>::min()) / kManagedBridgeValueScale) {
        return std::numeric_limits<std::int32_t>::min();
    }
    if (value > static_cast<double>(std::numeric_limits<std::int32_t>::max()) / kManagedBridgeValueScale) {
        return std::numeric_limits<std::int32_t>::max();
    }
    return static_cast<std::int32_t>(std::llround(value * kManagedBridgeValueScale));
}

std::uintptr_t DistanceFromPreferredSize(std::uintptr_t size) {
    return size > kPreferredResourceStateRegionSize ? size - kPreferredResourceStateRegionSize : kPreferredResourceStateRegionSize - size;
}

std::vector<std::pair<std::uintptr_t, std::uintptr_t>> FallbackResourceStateRegions() {
    std::vector<std::pair<std::uintptr_t, std::uintptr_t>> regions;
    std::uintptr_t cursor = 0;
    MEMORY_BASIC_INFORMATION info{};
    while (VirtualQuery(reinterpret_cast<const void*>(cursor), &info, sizeof(info)) == sizeof(info)) {
        const auto base = reinterpret_cast<std::uintptr_t>(info.BaseAddress);
        const auto size = static_cast<std::uintptr_t>(info.RegionSize);
        const std::uintptr_t end = SaturatingAdd(base, size);
        if (info.State == MEM_COMMIT
            && info.Type == MEM_PRIVATE
            && size <= kMaxFallbackRegionScanSize
            && IsReadableProtect(info.Protect)) {
            regions.emplace_back(base, size);
        }

        if (end <= cursor) {
            break;
        }
        cursor = end;
    }
    std::sort(regions.begin(), regions.end(), [](const auto& left, const auto& right) {
        const std::uintptr_t left_distance = DistanceFromPreferredSize(left.second);
        const std::uintptr_t right_distance = DistanceFromPreferredSize(right.second);
        if (left_distance != right_distance) {
            return left_distance < right_distance;
        }
        if (left.second != right.second) {
            return left.second < right.second;
        }
        return left.first < right.first;
    });
    return regions;
}

std::uintptr_t ScanRegionForResourceState(
    std::uintptr_t base,
    std::uintptr_t size,
    const std::vector<ScanPattern>& patterns,
    const std::map<std::string, std::int32_t>& known,
    const auto& matches) {
    if (size < kResourceStateByteSize) {
        return 0;
    }
    const auto* data = reinterpret_cast<const std::uint8_t*>(base);
    const std::uintptr_t end = base + size;
    for (const auto& pattern : patterns) {
        if (pattern.bytes.empty() || pattern.bytes.size() > size) {
            continue;
        }
        for (std::uintptr_t offset = 0; offset + pattern.bytes.size() <= size; offset += sizeof(std::int32_t)) {
            if (std::memcmp(data + offset, pattern.bytes.data(), pattern.bytes.size()) != 0) {
                continue;
            }
            if (pattern.base_delta < 0 && offset < static_cast<std::uintptr_t>(-pattern.base_delta)) {
                continue;
            }
            const std::uintptr_t candidate = base + offset + pattern.base_delta;
            if ((candidate % sizeof(std::int32_t)) != 0) {
                continue;
            }
            if (candidate < base || candidate + kResourceStateByteSize > end) {
                continue;
            }
            if (matches(candidate, known)) {
                return candidate;
            }
        }
    }
    return 0;
}

}  // namespace

void ResourceState::UpdateCapture(std::string feature_name, std::string slot_name, std::uintptr_t value) {
    captures_[std::move(feature_name)][std::move(slot_name)] = CapturedSlot{value, 0};
}

void ResourceState::TrackCaptureSlot(std::string feature_name, std::string slot_name, std::uintptr_t slot_address) {
    captures_[std::move(feature_name)][std::move(slot_name)] = CapturedSlot{0, slot_address};
}

ResourceReadResult ResourceState::ResolveCapturedAddress(const generated::ResourceDefinition& resource) const {
    std::uintptr_t address = 0;
    const auto feature = captures_.find(resource.feature_name);
    if (feature == captures_.end()) {
        return {false, ResourceReadError::MissingCapture, 0, 0};
    }

    for (std::size_t index = 0; index < resource.slot_count; ++index) {
        const auto slot = feature->second.find(resource.slots[index]);
        if (slot == feature->second.end()) {
            return {false, ResourceReadError::MissingCapture, 0, 0};
        }
        std::uintptr_t value = slot->second.value;
        if (slot->second.slot_address != 0) {
            std::memcpy(&value, reinterpret_cast<const void*>(slot->second.slot_address), sizeof(value));
        }
        if (value == 0) {
            return {false, ResourceReadError::MissingCapture, 0, 0};
        }
        address += value;
    }
    address += resource.dynamic_offset + resource.constant_offset;
    if (address == 0) {
        return {false, ResourceReadError::InvalidAddress, 0, 0};
    }
    return {true, ResourceReadError::None, address, 0, kSourceCapture};
}

ResourceReadResult ResourceState::ResolveAddress(const generated::ResourceDefinition& resource) const {
    if (std::string_view(resource.feature_name) != kResourceStateFeature) {
        return ResolveCapturedAddress(resource);
    }

    const std::uintptr_t base = LocateResourceState();
    if (base == 0) {
        return {false, ResourceReadError::MissingCapture, 0, 0};
    }
    const std::uintptr_t address = base + resource.dynamic_offset + resource.constant_offset;
    if (address == 0) {
        return {false, ResourceReadError::InvalidAddress, 0, 0};
    }
    return {true, ResourceReadError::None, address, 0, resource_state_source_};
}

ResourceReadResult ResourceState::Read(const generated::ResourceDefinition& resource) const {
    if (std::string_view(resource.feature_name) == kResourceStateFeature) {
        ResourceReadResult bridge_result;
        if (TryReadResourceStateViaManagedBridge(resource, bridge_result)) {
            return bridge_result;
        }
    }

    auto result = ResolveAddress(resource);
    if (!result.ok) {
        return result;
    }

    std::int32_t value = 0;
    std::memcpy(&value, reinterpret_cast<const void*>(result.address), sizeof(value));
    result.value = value;
    return result;
}

ResourceReadResult ResourceState::Write(const generated::ResourceDefinition& resource, std::int32_t value) const {
    if (std::string_view(resource.feature_name) == kResourceStateFeature) {
        ResourceReadResult bridge_result;
        if (TryWriteResourceStateViaManagedBridge(resource, value, bridge_result)) {
            return bridge_result;
        }
    }

    auto result = ResolveAddress(resource);
    if (!result.ok) {
        return result;
    }

    if (std::string_view(resource.feature_name) == kResourceStateFeature
        && std::string_view(result.source) == kSourceMonoStatic
        && TryWriteResourceStateViaMono(resource, value, result)) {
        return result;
    }

    DWORD old_protect = 0;
    auto* target = reinterpret_cast<void*>(result.address);
    if (!VirtualProtect(target, sizeof(value), PAGE_READWRITE, &old_protect)) {
        return {false, ResourceReadError::InvalidAddress, result.address, 0};
    }
    std::memcpy(target, &value, sizeof(value));
    DWORD unused = 0;
    VirtualProtect(target, sizeof(value), old_protect, &unused);

    if (std::string_view(resource.feature_name) == kResourceStateFeature) {
        Sleep(50);
    }
    std::int32_t verified = 0;
    std::memcpy(&verified, reinterpret_cast<const void*>(result.address), sizeof(verified));
    result.value = verified;
    result.retained = verified == value;
    return result;
}

std::string ResourceState::DebugProbe(std::string_view resource_id, std::int32_t value, bool write) const {
    std::int32_t resource_type = -1;
    if (!resource_id.empty() && !ResourceTypeForManagedBridge(resource_id, resource_type)) {
        return {};
    }

    std::string json;
    if (!InvokeManagedBridgeJson(write ? "DebugWriteResource" : "DebugProbeResource", resource_type, value, json)) {
        return {};
    }
    return json;
}

std::string ResourceState::ManagedFeatureState(std::string_view feature_id) const {
    std::int32_t feature_type = 0;
    if (!ManagedFeatureIdForBridge(feature_id, feature_type)) {
        return {};
    }

    std::string json;
    if (!InvokeManagedBridgeJson("FeatureStateJson", feature_type, 0, json)) {
        return {};
    }
    return json;
}

std::string ResourceState::SetManagedFeature(std::string_view feature_id, bool enabled) const {
    std::int32_t feature_type = 0;
    if (!ManagedFeatureIdForBridge(feature_id, feature_type)) {
        return {};
    }

    std::string json;
    if (!InvokeManagedBridgeJson("FeatureSetJson", feature_type, enabled ? 1 : 0, json)) {
        return {};
    }
    return json;
}

std::string ResourceState::TickManagedFeatures() const {
    std::string json;
    if (!InvokeManagedBridgeJson("FeatureTickJson", 0, 0, json)) {
        return {};
    }
    return json;
}

std::string ResourceState::ManagedParamState(std::string_view param_id) const {
    std::int32_t param_type = 0;
    if (!ManagedParamIdForBridge(param_id, param_type)) {
        return {};
    }

    std::string json;
    if (!InvokeManagedBridgeJson("ParamStateJson", param_type, 0, json)) {
        return {};
    }
    return json;
}

std::string ResourceState::SetManagedParam(std::string_view param_id, double value) const {
    std::int32_t param_type = 0;
    if (!ManagedParamIdForBridge(param_id, param_type)) {
        return {};
    }

    std::string json;
    if (!InvokeManagedBridgeJson("ParamSetJson", param_type, ScaleManagedBridgeValue(value), json)) {
        return {};
    }
    return json;
}

std::string ResourceState::CurrentUnitState() const {
    std::string json;
    if (!InvokeManagedBridgeJson("UnitEditorStateJson", 0, 0, json)) {
        return {};
    }
    return json;
}

std::string ResourceState::SetCurrentUnitField(std::int32_t field_id, double value) const {
    std::string json;
    if (!InvokeManagedBridgeJson("UnitEditorSetJson", field_id, ScaleManagedBridgeValue(value), json)) {
        return {};
    }
    return json;
}

std::string ResourceState::RestoreManagedFeatures() const {
    std::string json;
    if (!InvokeManagedBridgeJson("FeatureRestoreJson", 0, 0, json)) {
        return {};
    }
    return json;
}

void ResourceState::ShutdownManagedBridgeDispatcher() const {
    ShutdownManagedBridgeDispatcherInternal();
}

bool ResourceState::HasFeatureCapture(const std::string& feature_name) const {
    if (std::string_view(feature_name) == kResourceStateFeature) {
        for (const auto& resource : generated::kResourceDefinitions) {
            if (std::string_view(resource.feature_name) != kResourceStateFeature) {
                continue;
            }
            ResourceReadResult bridge_result;
            if (TryReadResourceStateViaManagedBridge(resource, bridge_result)) {
                return true;
            }
        }

        const auto known = ReadAvailableCapturedResourceValues();
        if (resource_state_address_ != 0) {
            if (std::string_view(resource_state_source_) == kSourceMonoStatic) {
                return ResourceStateLooksPlausible(resource_state_address_);
            }
            return ResourceStateMatches(resource_state_address_, known);
        }

        if (const std::uintptr_t mono = TryLocateResourceStateViaMono(); mono != 0) {
            resource_state_address_ = mono;
            resource_state_source_ = kSourceMonoStatic;
            failed_resource_state_scan_signature_.clear();
            return true;
        }
        return false;
    }
    return captures_.find(feature_name) != captures_.end();
}

bool ResourceState::HasAnyCapture() const {
    return !captures_.empty();
}

std::uintptr_t ResourceState::LocateResourceState() const {
    const auto known = ReadAvailableCapturedResourceValues();
    if (resource_state_address_ != 0) {
        if (std::string_view(resource_state_source_) == kSourceMonoStatic) {
            if (ResourceStateLooksPlausible(resource_state_address_)) {
                return resource_state_address_;
            }
        } else if (ResourceStateMatches(resource_state_address_, known)) {
            return resource_state_address_;
        }
        resource_state_address_ = 0;
        resource_state_source_ = kSourceNone;
    }

    if (const std::uintptr_t mono = TryLocateResourceStateViaMono(); mono != 0) {
        resource_state_address_ = mono;
        resource_state_source_ = kSourceMonoStatic;
        failed_resource_state_scan_signature_.clear();
        return mono;
    }

    const std::string scan_signature = KnownSignature(known);
    if (failed_resource_state_scan_signature_ == scan_signature) {
        return 0;
    }

    if (const std::uintptr_t direct = TryLocateResourceStateFromCapturedAddresses(known); direct != 0) {
        resource_state_address_ = direct;
        resource_state_source_ = kSourceCapturedAddress;
        failed_resource_state_scan_signature_.clear();
        return direct;
    }

    const auto patterns = BuildScanPatterns(known);
    if (patterns.empty()) {
        return 0;
    }

    for (const auto& [base, size] : CapturedResourceRegions()) {
        if (size > kMaxCapturedRegionScanSize) {
            continue;
        }
        const std::uintptr_t candidate = ScanRegionForResourceState(
            base,
            size,
            patterns,
            known,
            [this](std::uintptr_t address, const std::map<std::string, std::int32_t>& values) {
                return ResourceStateMatches(address, values);
            });
        if (candidate != 0) {
            resource_state_address_ = candidate;
            resource_state_source_ = kSourceCapturedRegionScan;
            failed_resource_state_scan_signature_.clear();
            return candidate;
        }
    }

    for (const auto& [base, size] : FallbackResourceStateRegions()) {
        const std::uintptr_t candidate = ScanRegionForResourceState(
            base,
            size,
            patterns,
            known,
            [this](std::uintptr_t address, const std::map<std::string, std::int32_t>& values) {
                return ResourceStateMatches(address, values);
            });
        if (candidate != 0) {
            resource_state_address_ = candidate;
            resource_state_source_ = kSourceFallbackRegionScan;
            failed_resource_state_scan_signature_.clear();
            return candidate;
        }
    }

    failed_resource_state_scan_signature_ = scan_signature;
    resource_state_source_ = kSourceNone;
    return 0;
}

std::uintptr_t ResourceState::TryLocateResourceStateViaMono() const {
    const MonoApi api = LoadMonoApi();
    MonoResourceStateLocation location;
    if (!FindMonoResourceStateLocation(api, location)) {
        return 0;
    }

    return ResourceStateLooksPlausible(location.address) ? location.address : 0;
}

bool ResourceState::TryReadResourceStateViaManagedBridge(
    const generated::ResourceDefinition& resource,
    ResourceReadResult& result) const {
    std::int32_t resource_type = 0;
    if (!ResourceTypeForManagedBridge(resource.id, resource_type)) {
        return false;
    }

    std::int32_t actual = 0;
    if (!InvokeManagedBridge("ReadResource", resource_type, 0, actual)) {
        return false;
    }

    result.ok = true;
    result.error = ResourceReadError::None;
    result.address = 0;
    result.value = actual;
    result.source = kSourceManagedBridge;
    result.retained = true;
    return true;
}

bool ResourceState::TryWriteResourceStateViaManagedBridge(
    const generated::ResourceDefinition& resource,
    std::int32_t value,
    ResourceReadResult& result) const {
    std::int32_t resource_type = 0;
    if (!ResourceTypeForManagedBridge(resource.id, resource_type)) {
        return false;
    }

    std::int32_t actual = 0;
    if (!InvokeManagedBridge("WriteResource", resource_type, value, actual)) {
        return false;
    }

    result.ok = true;
    result.error = ResourceReadError::None;
    result.address = 0;
    result.value = actual;
    result.source = kSourceManagedBridge;
    result.retained = actual == std::max<std::int32_t>(0, value);
    return true;
}

bool ResourceState::TryWriteResourceStateViaMono(
    const generated::ResourceDefinition& resource,
    std::int32_t value,
    ResourceReadResult& result) const {
    const std::uint32_t offset = resource.dynamic_offset + resource.constant_offset;
    if ((offset % sizeof(std::int32_t)) != 0 || offset >= kResourceStateByteSize) {
        return false;
    }

    const MonoApi api = LoadMonoApi();
    MonoResourceStateLocation location;
    if (!FindMonoResourceStateLocation(api, location) || !ResourceStateLooksPlausible(location.address)) {
        return false;
    }

    std::int32_t values[7] = {};
    std::memcpy(values, reinterpret_cast<const void*>(location.address), sizeof(values));
    values[offset / sizeof(std::int32_t)] = value;
    api.field_static_set_value(location.vtable, location.field, values);

    resource_state_address_ = location.address;
    resource_state_source_ = kSourceMonoStatic;
    result.address = location.address + offset;
    result.source = kSourceMonoStatic;

    Sleep(50);
    std::int32_t verified = 0;
    std::memcpy(&verified, reinterpret_cast<const void*>(result.address), sizeof(verified));
    result.value = verified;
    result.retained = verified == value;
    return true;
}

std::uintptr_t ResourceState::TryLocateResourceStateFromCapturedAddresses(const std::map<std::string, std::int32_t>& known) const {
    if (known.size() < 2) {
        return 0;
    }
    std::map<std::uintptr_t, int> candidate_hits;
    for (std::string_view name : {"food", "wood", "stone", "iron"}) {
        std::uintptr_t resource_address = 0;
        std::uintptr_t resource_offset = 0;
        if (!ResourceStateOffsetForCapturedResource(name, resource_offset) || !ReadCapturedResourceAddress(name, resource_address)) {
            continue;
        }
        if (resource_address < resource_offset) {
            continue;
        }
        const std::uintptr_t candidate = resource_address - resource_offset;
        if (!IsReadableRange(candidate, kResourceStateByteSize)) {
            continue;
        }
        if (ResourceStateMatches(candidate, known)) {
            const int hits = ++candidate_hits[candidate];
            if (hits >= 2) {
                return candidate;
            }
        }
    }
    return 0;
}

std::map<std::string, std::int32_t> ResourceState::ReadAvailableCapturedResourceValues() const {
    std::map<std::string, std::int32_t> values;
    for (std::string_view name : {"wood", "stone", "iron"}) {
        std::int32_t value = 0;
        if (ReadCapturedResourceValue(name, value)) {
            values.emplace(std::string(name), value);
        }
    }
    return values;
}

bool ResourceState::ReadCapturedResourceValue(std::string_view resource_id, std::int32_t& value) const {
    std::uintptr_t address = 0;
    if (!ReadCapturedResourceAddress(resource_id, address)) {
        return false;
    }
    std::memcpy(&value, reinterpret_cast<const void*>(address), sizeof(value));
    return IsPlausibleResourceValue(value);
}

bool ResourceState::ReadCapturedResourceAddress(std::string_view resource_id, std::uintptr_t& address) const {
    for (const auto& resource : generated::kResourceDefinitions) {
        if (resource_id != resource.id || std::string_view(resource.feature_name) == kResourceStateFeature) {
            continue;
        }
        const auto result = ResolveCapturedAddress(resource);
        if (!result.ok) {
            return false;
        }
        address = result.address;
        return true;
    }
    return false;
}

std::vector<std::pair<std::uintptr_t, std::uintptr_t>> ResourceState::CapturedResourceRegions() const {
    std::vector<std::pair<std::uintptr_t, std::uintptr_t>> regions;
    for (std::string_view name : {"wood", "stone", "iron"}) {
        std::uintptr_t address = 0;
        if (!ReadCapturedResourceAddress(name, address)) {
            continue;
        }
        MEMORY_BASIC_INFORMATION info{};
        if (VirtualQuery(reinterpret_cast<const void*>(address), &info, sizeof(info)) != sizeof(info)) {
            continue;
        }
        const auto allocation_base = reinterpret_cast<std::uintptr_t>(info.AllocationBase != nullptr ? info.AllocationBase : info.BaseAddress);
        std::uintptr_t cursor = allocation_base;
        std::uintptr_t scanned = 0;
        const std::uintptr_t head_end = SaturatingAdd(allocation_base, kCapturedAllocationHeadScanSize);
        const std::uintptr_t capture_start = address > kCapturedAddressScanRadius ? address - kCapturedAddressScanRadius : 0;
        const std::uintptr_t capture_end = SaturatingAdd(address, kCapturedAddressScanRadius);
        const std::uintptr_t query_end = std::max(head_end, capture_end);
        while (VirtualQuery(reinterpret_cast<const void*>(cursor), &info, sizeof(info)) == sizeof(info)
            && reinterpret_cast<std::uintptr_t>(info.AllocationBase != nullptr ? info.AllocationBase : info.BaseAddress) == allocation_base
            && cursor < query_end
            && scanned < kMaxCapturedRegionScanSize) {
            const auto base = reinterpret_cast<std::uintptr_t>(info.BaseAddress);
            const auto size = static_cast<std::uintptr_t>(info.RegionSize);
            const std::uintptr_t end = SaturatingAdd(base, size);
            if (info.State == MEM_COMMIT && IsReadableProtect(info.Protect)) {
                AddClippedScanRange(regions, base, end, allocation_base, head_end);
                AddClippedScanRange(regions, base, end, capture_start, capture_end);
            }
            const std::uintptr_t next = end;
            if (next <= cursor) {
                break;
            }
            scanned += size;
            cursor = next;
        }
    }
    MergeScanRanges(regions);
    return regions;
}

bool ResourceState::ResourceStateLooksPlausible(std::uintptr_t address) const {
    if (!IsReadableRange(address, kResourceStateByteSize)) {
        return false;
    }

    std::int32_t values[7] = {};
    std::memcpy(values, reinterpret_cast<const void*>(address), sizeof(values));
    for (const std::int32_t value : values) {
        if (!IsPlausibleResourceValue(value)) {
            return false;
        }
    }
    return true;
}

bool ResourceState::ResourceStateMatches(std::uintptr_t address, const std::map<std::string, std::int32_t>& known) const {
    if (!ResourceStateLooksPlausible(address)) {
        return false;
    }

    std::int32_t values[7] = {};
    std::memcpy(values, reinterpret_cast<const void*>(address), sizeof(values));

    const auto matches = [&known](const char* name, std::int32_t actual) {
        const auto found = known.find(name);
        return found == known.end() || found->second == actual;
    };
    return matches("food", values[0])
        && matches("wood", values[2])
        && matches("stone", values[3])
        && matches("iron", values[4]);
}

}  // namespace diplomacy
