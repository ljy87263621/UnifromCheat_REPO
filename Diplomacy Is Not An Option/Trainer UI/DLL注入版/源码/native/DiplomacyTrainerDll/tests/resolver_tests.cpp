#include <cassert>
#include <cstdint>
#include <fstream>
#include <string>
#include <vector>

#include <windows.h>

#include "diplomacy/generated/features.hpp"
#include "diplomacy/module_resolver.h"
#include "diplomacy/pattern_resolver.h"

namespace {

using diplomacy::PatternByte;
using diplomacy::PatternError;
using diplomacy::PatternResolver;
using diplomacy::ResolvedFeature;

std::vector<std::uint8_t> Bytes(std::initializer_list<std::uint8_t> values) {
    return std::vector<std::uint8_t>(values);
}

void TestParsePatternSupportsWildcards() {
    const auto parsed = diplomacy::ParseAobPattern("48 8B ?? 00");
    assert(parsed.size() == 4);
    assert(parsed[0].value == 0x48);
    assert(!parsed[0].wildcard);
    assert(parsed[2].wildcard);
}

void TestResolveUsesAnchorOffsetAndOriginalBytes() {
    const std::vector<std::uint8_t> image = Bytes({0x90, 0x48, 0x8B, 0x11, 0x00, 0xCC});
    diplomacy::FeaturePatternSpec spec{
        "sample",
        "48 8B ?? 00",
        "8B 11",
        1,
        2,
        false,
        false,
        -1,
        0x1000,
    };
    const auto result = PatternResolver::Resolve(image.data(), image.size(), 0x2000, spec);
    assert(result.ok);
    assert(result.value.rva == 0x2002);
    assert(result.value.match_count == 1);
    assert(result.value.selection_method == "single");
}

void TestResolveSelectsCandidateIndex() {
    const std::vector<std::uint8_t> image = Bytes({
        0x48, 0x8B, 0x01, 0x00,
        0x90,
        0x48, 0x8B, 0x02, 0x00,
    });
    diplomacy::FeaturePatternSpec spec{
        "sample",
        "48 8B ?? 00",
        "8B 02",
        1,
        2,
        true,
        true,
        1,
        0,
    };
    const auto result = PatternResolver::Resolve(image.data(), image.size(), 0x3000, spec);
    assert(result.ok);
    assert(result.value.rva == 0x3006);
    assert(result.value.match_count == 2);
    assert(result.value.ambiguous);
    assert(result.value.selection_method == "candidate_index");
}

void TestResolveSelectsNearestRvaHint() {
    const std::vector<std::uint8_t> image = Bytes({
        0x48, 0x8B, 0x01, 0x00,
        0x90,
        0x48, 0x8B, 0x02, 0x00,
    });
    diplomacy::FeaturePatternSpec spec{
        "sample",
        "48 8B ?? 00",
        "8B 02",
        1,
        2,
        true,
        false,
        -1,
        0x3006,
    };
    const auto result = PatternResolver::Resolve(image.data(), image.size(), 0x3000, spec);
    assert(result.ok);
    assert(result.value.rva == 0x3006);
    assert(result.value.selection_method == "rva_hint");
}

void TestOriginalBytesMismatchBlocksResolution() {
    const std::vector<std::uint8_t> image = Bytes({0x48, 0x8B, 0x01, 0x00});
    diplomacy::FeaturePatternSpec spec{
        "sample",
        "48 8B ?? 00",
        "CC CC",
        1,
        2,
        false,
        false,
        -1,
        0,
    };
    const auto result = PatternResolver::Resolve(image.data(), image.size(), 0, spec);
    assert(!result.ok);
    assert(result.error == PatternError::OriginalBytesMismatch);
}

void TestPeTextSectionIsLocatedFromLoadedModule() {
    const HMODULE current = GetModuleHandleW(nullptr);
    const auto section = diplomacy::FindTextSection(current);
    assert(section.has_value());
    assert(section->base != nullptr);
    assert(section->size > 0);
    assert(section->rva > 0);
}

}  // namespace

int main() {
    TestParsePatternSupportsWildcards();
    TestResolveUsesAnchorOffsetAndOriginalBytes();
    TestResolveSelectsCandidateIndex();
    TestResolveSelectsNearestRvaHint();
    TestOriginalBytesMismatchBlocksResolution();
    TestPeTextSectionIsLocatedFromLoadedModule();
    return 0;
}
