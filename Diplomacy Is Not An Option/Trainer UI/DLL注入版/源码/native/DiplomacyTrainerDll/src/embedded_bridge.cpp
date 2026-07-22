#include "diplomacy/embedded_bridge.h"

#include <fstream>
#include <iterator>
#include <mutex>
#include <sstream>
#include <string_view>

#include <windows.h>

#include "diplomacy/json_util.h"

namespace diplomacy {
namespace {

std::mutex g_bridge_mutex;
std::string g_bridge_path;
bool g_bridge_attempted = false;

std::wstring AsciiToWide(std::string_view value) {
    std::wstring out;
    out.reserve(value.size());
    for (const char ch : value) {
        out.push_back(static_cast<wchar_t>(ch));
    }
    return out;
}

std::string WideToUtf8(const std::wstring& value) {
    if (value.empty()) {
        return {};
    }
    const int size = WideCharToMultiByte(CP_UTF8, 0, value.c_str(), static_cast<int>(value.size()), nullptr, 0, nullptr, nullptr);
    std::string result(static_cast<std::size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, value.c_str(), static_cast<int>(value.size()), result.data(), size, nullptr, nullptr);
    return result;
}

std::wstring LocalAppDataRoot() {
    DWORD required = GetEnvironmentVariableW(L"LOCALAPPDATA", nullptr, 0);
    if (required == 0) {
        wchar_t temp[MAX_PATH] = {};
        const DWORD length = GetTempPathW(static_cast<DWORD>(std::size(temp)), temp);
        return length == 0 ? L"." : std::wstring(temp, length);
    }

    std::wstring value(required, L'\0');
    const DWORD written = GetEnvironmentVariableW(L"LOCALAPPDATA", value.data(), required);
    if (written == 0 || written >= required) {
        return L".";
    }
    value.resize(written);
    return value;
}

bool EnsureDirectory(const std::wstring& path) {
    if (CreateDirectoryW(path.c_str(), nullptr) != 0) {
        return true;
    }
    const DWORD error = GetLastError();
    return error == ERROR_ALREADY_EXISTS;
}

std::wstring EmbeddedBridgeDirectory() {
    std::wstring root = LocalAppDataRoot();
    if (!root.empty() && root.back() != L'\\' && root.back() != L'/') {
        root.push_back(L'\\');
    }
    root += L"DiplomacyTrainer";
    (void)EnsureDirectory(root);
    root += L"\\runtime";
    (void)EnsureDirectory(root);
    root.push_back(L'\\');
    root += AsciiToWide(EmbeddedManagedBridgeSha256());
    (void)EnsureDirectory(root);
    return root;
}

bool FileMatchesSize(const std::wstring& path, std::size_t expected_size) {
    WIN32_FILE_ATTRIBUTE_DATA data{};
    if (GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &data) == 0) {
        return false;
    }
    const auto actual = (static_cast<unsigned long long>(data.nFileSizeHigh) << 32u) | data.nFileSizeLow;
    return actual == expected_size;
}

}  // namespace

std::string EnsureEmbeddedManagedBridgeRuntime() {
    std::lock_guard lock(g_bridge_mutex);
    if (g_bridge_attempted) {
        return g_bridge_path;
    }
    g_bridge_attempted = true;

    const auto* data = EmbeddedManagedBridgeData();
    const std::size_t size = EmbeddedManagedBridgeSize();
    if (data == nullptr || size == 0 || std::string_view(EmbeddedManagedBridgeSha256()).empty()) {
        return {};
    }

    std::wstring path = EmbeddedBridgeDirectory();
    if (!path.empty() && path.back() != L'\\' && path.back() != L'/') {
        path.push_back(L'\\');
    }
    path += AsciiToWide(kManagedBridgeDllName);

    if (!FileMatchesSize(path, size)) {
        std::ofstream out(path.c_str(), std::ios::binary | std::ios::trunc);
        if (!out) {
            return {};
        }
        out.write(reinterpret_cast<const char*>(data), static_cast<std::streamsize>(size));
        if (!out) {
            return {};
        }
    }

    g_bridge_path = WideToUtf8(path);
    return g_bridge_path;
}

std::string EmbeddedManagedBridgeStatusJson() {
    const bool embedded = EmbeddedManagedBridgeSize() != 0;
    const std::string path = EnsureEmbeddedManagedBridgeRuntime();
    std::ostringstream out;
    out << "{\"assembly\":" << JsonString(kManagedBridgeAssemblyName)
        << ",\"dllName\":" << JsonString(kManagedBridgeDllName)
        << ",\"embedded\":" << (embedded ? "true" : "false")
        << ",\"size\":" << EmbeddedManagedBridgeSize()
        << ",\"sha256\":" << JsonString(EmbeddedManagedBridgeSha256())
        << ",\"cachePath\":";
    if (path.empty()) {
        out << "null";
    } else {
        out << JsonString(path);
    }
    out << '}';
    return out.str();
}

}  // namespace diplomacy
