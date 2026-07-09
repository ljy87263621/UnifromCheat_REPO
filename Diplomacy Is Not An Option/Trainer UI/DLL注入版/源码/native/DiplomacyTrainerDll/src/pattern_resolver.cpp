#include "diplomacy/pattern_resolver.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <limits>
#include <sstream>

namespace diplomacy {
namespace {

std::vector<std::string> SplitTokens(std::string_view value) {
    std::vector<std::string> tokens;
    std::string current;
    for (const char ch : value) {
        if (std::isspace(static_cast<unsigned char>(ch)) != 0) {
            if (!current.empty()) {
                tokens.push_back(current);
                current.clear();
            }
            continue;
        }
        current.push_back(ch);
    }
    if (!current.empty()) {
        tokens.push_back(current);
    }
    return tokens;
}

bool MatchesAt(const std::uint8_t* data, std::size_t size, std::size_t offset, const std::vector<PatternByte>& pattern) {
    if (offset + pattern.size() > size) {
        return false;
    }
    for (std::size_t index = 0; index < pattern.size(); ++index) {
        if (!pattern[index].wildcard && data[offset + index] != pattern[index].value) {
            return false;
        }
    }
    return true;
}

bool BytesEqualAt(const std::uint8_t* data, std::size_t size, std::size_t offset, const std::vector<std::uint8_t>& expected) {
    if (offset + expected.size() > size) {
        return false;
    }
    for (std::size_t index = 0; index < expected.size(); ++index) {
        if (data[offset + index] != expected[index]) {
            return false;
        }
    }
    return true;
}

std::size_t SelectNearestRva(
    const std::vector<std::size_t>& matches,
    std::uint32_t base_rva,
    std::uint32_t anchor_offset,
    std::uint32_t rva_hint) {
    std::size_t best_index = 0;
    std::uint64_t best_distance = std::numeric_limits<std::uint64_t>::max();
    for (std::size_t index = 0; index < matches.size(); ++index) {
        const auto rva = static_cast<std::uint64_t>(base_rva) + matches[index] + anchor_offset;
        const auto hint = static_cast<std::uint64_t>(rva_hint);
        const auto distance = rva > hint ? rva - hint : hint - rva;
        if (distance < best_distance) {
            best_distance = distance;
            best_index = index;
        }
    }
    return best_index;
}

PatternResolveResult Fail(PatternError error, std::string message) {
    PatternResolveResult result;
    result.error = error;
    result.message = std::move(message);
    return result;
}

}  // namespace

std::vector<PatternByte> ParseAobPattern(std::string_view pattern) {
    std::vector<PatternByte> bytes;
    for (const auto& token : SplitTokens(pattern)) {
        if (token == "?" || token == "??") {
            bytes.push_back(PatternByte{0, true});
            continue;
        }
        if (token.size() != 2 || !std::isxdigit(static_cast<unsigned char>(token[0])) || !std::isxdigit(static_cast<unsigned char>(token[1]))) {
            return {};
        }
        bytes.push_back(PatternByte{static_cast<std::uint8_t>(std::strtoul(token.c_str(), nullptr, 16)), false});
    }
    return bytes;
}

std::vector<std::uint8_t> ParseHexBytes(std::string_view bytes) {
    std::vector<std::uint8_t> result;
    for (const auto& token : SplitTokens(bytes)) {
        if (token.size() != 2 || !std::isxdigit(static_cast<unsigned char>(token[0])) || !std::isxdigit(static_cast<unsigned char>(token[1]))) {
            return {};
        }
        result.push_back(static_cast<std::uint8_t>(std::strtoul(token.c_str(), nullptr, 16)));
    }
    return result;
}

PatternResolveResult PatternResolver::Resolve(
    const std::uint8_t* data,
    std::size_t size,
    std::uint32_t base_rva,
    const FeaturePatternSpec& spec) {
    const auto pattern = ParseAobPattern(spec.signature);
    const auto original = ParseHexBytes(spec.original_hex);
    if (data == nullptr || size == 0 || pattern.empty() || original.empty()) {
        return Fail(PatternError::InvalidPattern, "invalid pattern input");
    }
    if (spec.anchor_offset + original.size() > pattern.size()) {
        return Fail(PatternError::InvalidPattern, "original bytes exceed pattern at anchor offset");
    }

    std::vector<std::size_t> matches;
    for (std::size_t offset = 0; offset + pattern.size() <= size; ++offset) {
        if (MatchesAt(data, size, offset, pattern)) {
            matches.push_back(offset);
        }
    }
    if (matches.empty()) {
        return Fail(PatternError::SignatureNotFound, "signature not found");
    }

    std::size_t selected_index = 0;
    std::string selection_method = "single";
    const bool ambiguous = matches.size() > 1;
    if (ambiguous) {
        if (!spec.allow_ambiguous) {
            return Fail(PatternError::SignatureAmbiguous, "signature is ambiguous");
        }
        if (spec.has_candidate_index) {
            if (spec.candidate_index < 0 || static_cast<std::size_t>(spec.candidate_index) >= matches.size()) {
                return Fail(PatternError::SignatureAmbiguous, "candidate index is out of range");
            }
            selected_index = static_cast<std::size_t>(spec.candidate_index);
            selection_method = "candidate_index";
        } else if (spec.rva_hint != 0) {
            selected_index = SelectNearestRva(matches, base_rva, spec.anchor_offset, spec.rva_hint);
            selection_method = "rva_hint";
        } else {
            return Fail(PatternError::SignatureAmbiguous, "ambiguous signature has no selector");
        }
    }

    const std::size_t anchor = matches[selected_index] + spec.anchor_offset;
    if (!BytesEqualAt(data, size, anchor, original)) {
        return Fail(PatternError::OriginalBytesMismatch, "original bytes mismatch");
    }

    PatternResolveResult result;
    result.ok = true;
    result.value.name = std::string(spec.name);
    result.value.rva = base_rva + static_cast<std::uint32_t>(anchor);
    result.value.match_count = matches.size();
    result.value.ambiguous = ambiguous;
    result.value.selection_method = std::move(selection_method);
    return result;
}

}  // namespace diplomacy
