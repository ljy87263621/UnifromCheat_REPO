#include "diplomacy/json_util.h"

#include <cctype>

namespace diplomacy {

std::string ExtractJsonString(std::string_view json, std::string_view key) {
    const std::string needle = "\"" + std::string(key) + "\"";
    const std::size_t key_pos = json.find(needle);
    if (key_pos == std::string_view::npos) {
        return {};
    }
    const std::size_t colon = json.find(':', key_pos + needle.size());
    if (colon == std::string_view::npos) {
        return {};
    }
    std::size_t quote = json.find('"', colon + 1);
    if (quote == std::string_view::npos) {
        return {};
    }

    std::string value;
    bool escaped = false;
    for (++quote; quote < json.size(); ++quote) {
        const char ch = json[quote];
        if (escaped) {
            switch (ch) {
                case 'n':
                    value.push_back('\n');
                    break;
                case 'r':
                    value.push_back('\r');
                    break;
                case 't':
                    value.push_back('\t');
                    break;
                default:
                    value.push_back(ch);
                    break;
            }
            escaped = false;
            continue;
        }
        if (ch == '\\') {
            escaped = true;
            continue;
        }
        if (ch == '"') {
            return value;
        }
        value.push_back(ch);
    }
    return {};
}

std::int64_t ExtractJsonInt(std::string_view json, std::string_view key, std::int64_t fallback) {
    const std::string needle = "\"" + std::string(key) + "\"";
    const std::size_t key_pos = json.find(needle);
    if (key_pos == std::string_view::npos) {
        return fallback;
    }
    const std::size_t colon = json.find(':', key_pos + needle.size());
    if (colon == std::string_view::npos) {
        return fallback;
    }
    std::size_t pos = colon + 1;
    while (pos < json.size() && std::isspace(static_cast<unsigned char>(json[pos])) != 0) {
        ++pos;
    }
    bool negative = false;
    if (pos < json.size() && json[pos] == '-') {
        negative = true;
        ++pos;
    }
    if (pos == json.size() || std::isdigit(static_cast<unsigned char>(json[pos])) == 0) {
        return fallback;
    }
    std::int64_t value = 0;
    while (pos < json.size() && std::isdigit(static_cast<unsigned char>(json[pos])) != 0) {
        value = value * 10 + (json[pos] - '0');
        ++pos;
    }
    return negative ? -value : value;
}

}  // namespace diplomacy
