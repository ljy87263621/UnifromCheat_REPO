#pragma once

#include <cstdint>
#include <sstream>
#include <string>

namespace diplomacy {

inline std::string JsonEscape(std::string_view value) {
    std::ostringstream out;
    for (const unsigned char ch : value) {
        switch (ch) {
            case '\\':
                out << "\\\\";
                break;
            case '"':
                out << "\\\"";
                break;
            case '\b':
                out << "\\b";
                break;
            case '\f':
                out << "\\f";
                break;
            case '\n':
                out << "\\n";
                break;
            case '\r':
                out << "\\r";
                break;
            case '\t':
                out << "\\t";
                break;
            default:
                if (ch < 0x20) {
                    out << "\\u";
                    constexpr char digits[] = "0123456789ABCDEF";
                    out << '0' << '0' << digits[(ch >> 4) & 0xF] << digits[ch & 0xF];
                } else {
                    out << ch;
                }
                break;
        }
    }
    return out.str();
}

inline std::string JsonString(std::string_view value) {
    return "\"" + JsonEscape(value) + "\"";
}

std::string ExtractJsonString(std::string_view json, std::string_view key);
bool ExtractJsonBool(std::string_view json, std::string_view key, bool fallback);
std::int64_t ExtractJsonInt(std::string_view json, std::string_view key, std::int64_t fallback);
double ExtractJsonDouble(std::string_view json, std::string_view key, double fallback);
std::string_view ExtractJsonObject(std::string_view json, std::string_view key);

}  // namespace diplomacy
