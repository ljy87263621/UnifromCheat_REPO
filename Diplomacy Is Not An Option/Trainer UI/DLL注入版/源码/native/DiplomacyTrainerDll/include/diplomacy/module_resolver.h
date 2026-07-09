#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include <windows.h>

namespace diplomacy {

struct ModuleTextSection {
    std::uint8_t* base = nullptr;
    std::size_t size = 0;
    std::uint32_t rva = 0;
};

struct ResolvedModule {
    HMODULE handle = nullptr;
    std::wstring name;
    ModuleTextSection text;
};

std::optional<ModuleTextSection> FindTextSection(HMODULE module);
std::optional<ResolvedModule> FindLoadedModule(std::wstring_view module_name);

}  // namespace diplomacy
