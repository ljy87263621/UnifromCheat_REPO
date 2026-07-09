#include "diplomacy/module_resolver.h"

#include <cwctype>
#include <cstring>
#include <string>

#include <psapi.h>

namespace diplomacy {
namespace {

bool EqualIgnoreCase(std::wstring_view left, std::wstring_view right) {
    if (left.size() != right.size()) {
        return false;
    }
    for (std::size_t index = 0; index < left.size(); ++index) {
        if (std::towlower(left[index]) != std::towlower(right[index])) {
            return false;
        }
    }
    return true;
}

std::wstring BaseName(const wchar_t* path) {
    std::wstring value(path == nullptr ? L"" : path);
    const std::size_t pos = value.find_last_of(L"\\/");
    if (pos == std::wstring::npos) {
        return value;
    }
    return value.substr(pos + 1);
}

}  // namespace

std::optional<ModuleTextSection> FindTextSection(HMODULE module) {
    if (module == nullptr) {
        return std::nullopt;
    }
    auto* base = reinterpret_cast<std::uint8_t*>(module);
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) {
        return std::nullopt;
    }
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) {
        return std::nullopt;
    }
    const auto* section = IMAGE_FIRST_SECTION(nt);
    for (WORD index = 0; index < nt->FileHeader.NumberOfSections; ++index, ++section) {
        char name[9] = {};
        std::memcpy(name, section->Name, 8);
        if (std::string_view(name) == ".text") {
            ModuleTextSection text;
            text.base = base + section->VirtualAddress;
            text.size = section->Misc.VirtualSize != 0 ? section->Misc.VirtualSize : section->SizeOfRawData;
            text.rva = section->VirtualAddress;
            return text;
        }
    }
    return std::nullopt;
}

std::optional<ResolvedModule> FindLoadedModule(std::wstring_view module_name) {
    HMODULE modules[1024] = {};
    DWORD needed = 0;
    HANDLE process = GetCurrentProcess();
    if (!EnumProcessModules(process, modules, sizeof(modules), &needed)) {
        return std::nullopt;
    }
    const std::size_t count = needed / sizeof(HMODULE);
    for (std::size_t index = 0; index < count; ++index) {
        wchar_t path[MAX_PATH] = {};
        if (GetModuleFileNameW(modules[index], path, MAX_PATH) == 0) {
            continue;
        }
        const std::wstring base_name = BaseName(path);
        if (!EqualIgnoreCase(base_name, module_name)) {
            continue;
        }
        auto text = FindTextSection(modules[index]);
        if (!text.has_value()) {
            return std::nullopt;
        }
        return ResolvedModule{modules[index], base_name, *text};
    }
    return std::nullopt;
}

}  // namespace diplomacy
