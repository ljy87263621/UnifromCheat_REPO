#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace diplomacy {

struct PatternByte {
    std::uint8_t value = 0;
    bool wildcard = false;
};

enum class PatternError {
    None,
    InvalidPattern,
    SignatureNotFound,
    SignatureAmbiguous,
    OriginalBytesMismatch,
};

struct FeaturePatternSpec {
    std::string_view name;
    std::string_view signature;
    std::string_view original_hex;
    std::uint32_t anchor_offset = 0;
    std::uint32_t overwrite_len = 0;
    bool allow_ambiguous = false;
    bool has_candidate_index = false;
    int candidate_index = -1;
    std::uint32_t rva_hint = 0;
};

struct ResolvedFeature {
    std::string name;
    std::uint32_t rva = 0;
    std::size_t match_count = 0;
    bool ambiguous = false;
    std::string selection_method;
};

struct PatternResolveResult {
    bool ok = false;
    ResolvedFeature value;
    PatternError error = PatternError::None;
    std::string message;
};

std::vector<PatternByte> ParseAobPattern(std::string_view pattern);
std::vector<std::uint8_t> ParseHexBytes(std::string_view bytes);

class PatternResolver {
public:
    static PatternResolveResult Resolve(
        const std::uint8_t* data,
        std::size_t size,
        std::uint32_t base_rva,
        const FeaturePatternSpec& spec);
};

}  // namespace diplomacy
