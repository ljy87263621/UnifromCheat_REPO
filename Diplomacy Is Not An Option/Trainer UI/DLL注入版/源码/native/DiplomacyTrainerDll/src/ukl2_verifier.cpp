#include "diplomacy/ukl2_verifier.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

#include <winsock2.h>
#include <windows.h>
#include <bcrypt.h>
#include <wincrypt.h>

namespace diplomacy {

namespace {

constexpr std::string_view kUkl2Marker = "UKL2";
constexpr std::string_view kManagementMarker = "UKMC1";
constexpr std::string_view kSellerMarker = "UKSC1";
constexpr std::string_view kMachineCodeNamespace = "HeroAcademyTrainer/mac/v1";
constexpr std::string_view kAuthorityId = "UnifiedKeygenRoot-2026-01";
constexpr std::string_view kRootKeyId =
    "573A1948FFDC6E4CA29C550826F55D352376B3CCD20CCAD6B3720A74A98CD2CB";
constexpr std::uint64_t kPolicyEpoch = 1;
constexpr std::uint64_t kMaximumCredentialLifetimeSeconds =
    10ULL * 365ULL * 24ULL * 60ULL * 60ULL;
constexpr std::uint64_t kTicksPerSecond = 10'000'000ULL;
constexpr std::uint64_t kClockSkewSeconds = 5ULL * 60ULL;
constexpr std::size_t kMaxEnvelopeLength = 64 * 1024;
constexpr std::size_t kMaxSegmentLength = 32 * 1024;

// Public trust anchor copied from the v0.2.4 product registry.  This is an
// SPKI DER value encoded with standard Base64; no private material is present.
constexpr std::string_view kRootPublicKeySpkiBase64 =
    "MFkwEwYHKoZIzj0CAQYIKoZIzj0DAQcDQgAECeoqZGDFisYK9KUVyqHoLStxw05K"
    "C0eMKTcQo365lqWuAidPxTxz+nbUsQLqHmeeAxMzlaP0OPXKhqaZBGHN+A==";

SponsorActivationState InvalidState(std::string machine_code, std::string message) {
    return SponsorActivationState{std::move(machine_code), false, {}, std::move(message), {}};
}

std::string TrimAscii(std::string_view value) {
    std::size_t first = 0;
    while (first < value.size() && std::isspace(static_cast<unsigned char>(value[first])) != 0) {
        ++first;
    }
    std::size_t last = value.size();
    while (last > first && std::isspace(static_cast<unsigned char>(value[last - 1])) != 0) {
        --last;
    }
    return std::string(value.substr(first, last - first));
}

bool IsHexDigit(unsigned char value) {
    return std::isdigit(value) != 0
        || (value >= 'A' && value <= 'F')
        || (value >= 'a' && value <= 'f');
}

char HexDigit(unsigned char value) {
    if (value <= 9) {
        return static_cast<char>('0' + value);
    }
    return static_cast<char>('A' + value - 10);
}

std::string EncodeBase64Url(const std::vector<unsigned char>& bytes) {
    constexpr char alphabet[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    std::string encoded;
    encoded.reserve(((bytes.size() + 2) / 3) * 4);
    std::size_t position = 0;
    while (position + 3 <= bytes.size()) {
        const std::uint32_t value = (static_cast<std::uint32_t>(bytes[position]) << 16)
            | (static_cast<std::uint32_t>(bytes[position + 1]) << 8)
            | static_cast<std::uint32_t>(bytes[position + 2]);
        encoded.push_back(alphabet[(value >> 18) & 0x3F]);
        encoded.push_back(alphabet[(value >> 12) & 0x3F]);
        encoded.push_back(alphabet[(value >> 6) & 0x3F]);
        encoded.push_back(alphabet[value & 0x3F]);
        position += 3;
    }
    const std::size_t remaining = bytes.size() - position;
    if (remaining == 1) {
        const std::uint32_t value = static_cast<std::uint32_t>(bytes[position]) << 16;
        encoded.push_back(alphabet[(value >> 18) & 0x3F]);
        encoded.push_back(alphabet[(value >> 12) & 0x3F]);
    } else if (remaining == 2) {
        const std::uint32_t value = (static_cast<std::uint32_t>(bytes[position]) << 16)
            | (static_cast<std::uint32_t>(bytes[position + 1]) << 8);
        encoded.push_back(alphabet[(value >> 18) & 0x3F]);
        encoded.push_back(alphabet[(value >> 12) & 0x3F]);
        encoded.push_back(alphabet[(value >> 6) & 0x3F]);
    }
    return encoded;
}

bool DecodeCanonicalBase64Url(
    std::string_view value,
    std::vector<unsigned char>& decoded,
    std::size_t maximum_length) {
    decoded.clear();
    if (value.empty() || value.size() > maximum_length || (value.size() % 4) == 1) {
        return false;
    }
    std::string base64;
    base64.reserve(value.size() + 3);
    for (const unsigned char ch : value) {
        if (std::isalnum(ch) == 0 && ch != '-' && ch != '_') {
            return false;
        }
        base64.push_back(ch == '-' ? '+' : (ch == '_' ? '/' : static_cast<char>(ch)));
    }
    base64.append((4 - base64.size() % 4) % 4, '=');
    DWORD decoded_length = 0;
    if (CryptStringToBinaryA(
            base64.c_str(),
            static_cast<DWORD>(base64.size()),
            CRYPT_STRING_BASE64,
            nullptr,
            &decoded_length,
            nullptr,
            nullptr) == 0) {
        return false;
    }
    decoded.resize(decoded_length);
    if (CryptStringToBinaryA(
            base64.c_str(),
            static_cast<DWORD>(base64.size()),
            CRYPT_STRING_BASE64,
            decoded.data(),
            &decoded_length,
            nullptr,
            nullptr) == 0) {
        decoded.clear();
        return false;
    }
    decoded.resize(decoded_length);
    return EncodeBase64Url(decoded) == value;
}

bool DecodeStandardBase64(std::string_view value, std::vector<unsigned char>& decoded) {
    DWORD decoded_length = 0;
    if (CryptStringToBinaryA(
            std::string(value).c_str(),
            static_cast<DWORD>(value.size()),
            CRYPT_STRING_BASE64,
            nullptr,
            &decoded_length,
            nullptr,
            nullptr) == 0) {
        return false;
    }
    decoded.resize(decoded_length);
    return CryptStringToBinaryA(
               std::string(value).c_str(),
               static_cast<DWORD>(value.size()),
               CRYPT_STRING_BASE64,
               decoded.data(),
               &decoded_length,
               nullptr,
               nullptr) != 0;
}

bool Sha256(std::string_view input, std::array<unsigned char, 32>& output) {
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    BCRYPT_HASH_HANDLE hash = nullptr;
    ULONG object_length = 0;
    ULONG written = 0;
    if (BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0
        || BCryptGetProperty(
               algorithm,
               BCRYPT_OBJECT_LENGTH,
               reinterpret_cast<PUCHAR>(&object_length),
               sizeof(object_length),
               &written,
               0) < 0) {
        if (algorithm != nullptr) {
            BCryptCloseAlgorithmProvider(algorithm, 0);
        }
        return false;
    }
    std::vector<unsigned char> object(object_length);
    const NTSTATUS created = BCryptCreateHash(
        algorithm,
        &hash,
        object.data(),
        static_cast<ULONG>(object.size()),
        nullptr,
        0,
        0);
    const NTSTATUS updated = created < 0
        ? created
        : BCryptHashData(
              hash,
              reinterpret_cast<PUCHAR>(const_cast<char*>(input.data())),
              static_cast<ULONG>(input.size()),
              0);
    const NTSTATUS finished = updated < 0
        ? updated
        : BCryptFinishHash(hash, output.data(), static_cast<ULONG>(output.size()), 0);
    if (hash != nullptr) {
        BCryptDestroyHash(hash);
    }
    BCryptCloseAlgorithmProvider(algorithm, 0);
    return finished >= 0;
}

std::string UpperHex(const unsigned char* bytes, std::size_t count) {
    std::string result;
    result.reserve(count * 2);
    for (std::size_t index = 0; index < count; ++index) {
        const unsigned char byte = bytes[index];
        result.push_back(HexDigit(static_cast<unsigned char>((byte >> 4) & 0x0F)));
        result.push_back(HexDigit(static_cast<unsigned char>(byte & 0x0F)));
    }
    return result;
}

bool ComputeSpkiKeyId(const std::vector<unsigned char>& spki, std::string& key_id) {
    std::array<unsigned char, 32> hash{};
    if (!Sha256(
            std::string_view(reinterpret_cast<const char*>(spki.data()), spki.size()),
            hash)) {
        return false;
    }
    key_id = UpperHex(hash.data(), hash.size());
    return true;
}

bool ReadDerLength(
    const std::vector<unsigned char>& input,
    std::size_t& position,
    std::size_t& length) {
    if (position >= input.size()) {
        return false;
    }
    const unsigned char first = input[position++];
    if ((first & 0x80) == 0) {
        length = first;
        return position + length <= input.size();
    }
    const std::size_t count = first & 0x7F;
    if (count == 0 || count > sizeof(std::size_t) || position + count > input.size()
        || input[position] == 0) {
        return false;
    }
    length = 0;
    for (std::size_t index = 0; index < count; ++index) {
        if (length > (std::numeric_limits<std::size_t>::max() >> 8)) {
            return false;
        }
        length = (length << 8) | input[position++];
    }
    return length >= 128 && position + length <= input.size();
}

bool CopyDerInteger(
    const std::vector<unsigned char>& input,
    std::size_t& position,
    std::array<unsigned char, 64>& signature,
    std::size_t offset) {
    if (position >= input.size() || input[position++] != 0x02) {
        return false;
    }
    std::size_t length = 0;
    if (!ReadDerLength(input, position, length) || length == 0 || length > 33
        || position + length > input.size()) {
        return false;
    }
    const std::size_t encoded_length = length;
    const unsigned char* value = input.data() + position;
    if (length > 1 && value[0] == 0 && (value[1] & 0x80) == 0) {
        return false;
    }
    if (value[0] & 0x80) {
        return false;
    }
    if (length == 33) {
        if (value[0] != 0) {
            return false;
        }
        ++value;
        --length;
    }
    std::memcpy(signature.data() + offset + (32 - length), value, length);
    position += encoded_length;
    return true;
}

bool DecodeDerSignature(
    const std::vector<unsigned char>& der,
    std::array<unsigned char, 64>& raw) {
    raw.fill(0);
    std::size_t position = 0;
    if (position >= der.size() || der[position++] != 0x30) {
        return false;
    }
    std::size_t sequence_length = 0;
    if (!ReadDerLength(der, position, sequence_length)
        || position + sequence_length != der.size()) {
        return false;
    }
    const std::size_t end = position + sequence_length;
    return CopyDerInteger(der, position, raw, 0)
        && CopyDerInteger(der, position, raw, 32)
        && position == end;
}

bool IsP256Spki(CERT_PUBLIC_KEY_INFO& info) {
    constexpr unsigned char kP256Oid[] = {0x06, 0x08, 0x2A, 0x86, 0x48, 0xCE, 0x3D, 0x03, 0x01, 0x07};
    return info.Algorithm.pszObjId != nullptr
        && std::strcmp(info.Algorithm.pszObjId, szOID_ECC_PUBLIC_KEY) == 0
        && info.Algorithm.Parameters.cbData == sizeof(kP256Oid)
        && info.Algorithm.Parameters.pbData != nullptr
        && std::memcmp(info.Algorithm.Parameters.pbData, kP256Oid, sizeof(kP256Oid)) == 0
        && info.PublicKey.cUnusedBits == 0
        && info.PublicKey.cbData == 65
        && info.PublicKey.pbData != nullptr
        && info.PublicKey.pbData[0] == 0x04;
}

bool ImportP256Spki(
    const std::vector<unsigned char>& der,
    BCRYPT_KEY_HANDLE& key) {
    key = nullptr;
    if (der.empty() || der.size() > kMaxSegmentLength) {
        return false;
    }
    std::size_t der_position = 1;
    std::size_t der_length = 0;
    if (der[0] != 0x30 || !ReadDerLength(der, der_position, der_length)
        || der_position + der_length != der.size()) {
        return false;
    }
    CERT_PUBLIC_KEY_INFO* info = nullptr;
    DWORD info_size = 0;
    if (CryptDecodeObjectEx(
            X509_ASN_ENCODING,
            X509_PUBLIC_KEY_INFO,
            der.data(),
            static_cast<DWORD>(der.size()),
            CRYPT_DECODE_ALLOC_FLAG,
            nullptr,
            &info,
            &info_size) == 0) {
        return false;
    }
    const bool algorithm_ok = info != nullptr && IsP256Spki(*info);
    const BOOL imported = algorithm_ok
        ? CryptImportPublicKeyInfoEx2(
              X509_ASN_ENCODING,
              info,
              0,
              nullptr,
              &key)
        : 0;
    if (info != nullptr) {
        LocalFree(info);
    }
    if (imported == 0 || key == nullptr) {
        if (key != nullptr) {
            BCryptDestroyKey(key);
            key = nullptr;
        }
        return false;
    }
    ULONG key_length = 0;
    ULONG written = 0;
    if (BCryptGetProperty(
            key,
            BCRYPT_KEY_LENGTH,
            reinterpret_cast<PUCHAR>(&key_length),
            sizeof(key_length),
            &written,
            0) < 0
        || key_length != 256) {
        BCryptDestroyKey(key);
        key = nullptr;
        return false;
    }
    return true;
}

bool VerifyDomainSignature(
    std::string_view marker,
    std::string_view payload_segment,
    const std::vector<unsigned char>& signature_der,
    const std::vector<unsigned char>& public_spki) {
    std::array<unsigned char, 64> signature{};
    if (!DecodeDerSignature(signature_der, signature)) {
        return false;
    }
    std::string signed_bytes;
    signed_bytes.reserve(marker.size() + 1 + payload_segment.size());
    signed_bytes.append(marker);
    signed_bytes.push_back('.');
    signed_bytes.append(payload_segment);
    std::array<unsigned char, 32> hash{};
    if (!Sha256(signed_bytes, hash)) {
        return false;
    }
    BCRYPT_KEY_HANDLE key = nullptr;
    if (!ImportP256Spki(public_spki, key)) {
        return false;
    }
    const NTSTATUS verified = BCryptVerifySignature(
        key,
        nullptr,
        hash.data(),
        static_cast<ULONG>(hash.size()),
        signature.data(),
        static_cast<ULONG>(signature.size()),
        0);
    BCryptDestroyKey(key);
    return verified >= 0;
}

bool IsValidUtf8(std::string_view value) {
    for (std::size_t index = 0; index < value.size();) {
        const unsigned char first = static_cast<unsigned char>(value[index]);
        if (first <= 0x7F) {
            ++index;
            continue;
        }
        std::size_t width = 0;
        std::uint32_t code_point = 0;
        if (first >= 0xC2 && first <= 0xDF) {
            width = 2;
            code_point = first & 0x1F;
        } else if (first >= 0xE0 && first <= 0xEF) {
            width = 3;
            code_point = first & 0x0F;
        } else if (first >= 0xF0 && first <= 0xF4) {
            width = 4;
            code_point = first & 0x07;
        } else {
            return false;
        }
        if (index + width > value.size()) {
            return false;
        }
        for (std::size_t offset = 1; offset < width; ++offset) {
            const unsigned char continuation = static_cast<unsigned char>(value[index + offset]);
            if ((continuation & 0xC0) != 0x80) {
                return false;
            }
            code_point = (code_point << 6) | (continuation & 0x3F);
        }
        if ((width == 2 && code_point < 0x80)
            || (width == 3 && code_point < 0x800)
            || (width == 4 && code_point < 0x10000)
            || code_point > 0x10FFFF
            || (code_point >= 0xD800 && code_point <= 0xDFFF)) {
            return false;
        }
        index += width;
    }
    return true;
}

void AppendCodePoint(std::uint32_t code_point, std::string& output) {
    if (code_point <= 0x7F) {
        output.push_back(static_cast<char>(code_point));
    } else if (code_point <= 0x7FF) {
        output.push_back(static_cast<char>(0xC0 | (code_point >> 6)));
        output.push_back(static_cast<char>(0x80 | (code_point & 0x3F)));
    } else if (code_point <= 0xFFFF) {
        output.push_back(static_cast<char>(0xE0 | (code_point >> 12)));
        output.push_back(static_cast<char>(0x80 | ((code_point >> 6) & 0x3F)));
        output.push_back(static_cast<char>(0x80 | (code_point & 0x3F)));
    } else {
        output.push_back(static_cast<char>(0xF0 | (code_point >> 18)));
        output.push_back(static_cast<char>(0x80 | ((code_point >> 12) & 0x3F)));
        output.push_back(static_cast<char>(0x80 | ((code_point >> 6) & 0x3F)));
        output.push_back(static_cast<char>(0x80 | (code_point & 0x3F)));
    }
}

class StrictJsonReader {
public:
    explicit StrictJsonReader(std::string_view input) : input_(input) {}

    bool BeginObject() { return Take('{'); }

    bool Field(std::string_view expected) {
        std::string actual;
        return String(actual) && actual == expected;
    }

    bool Colon() { return Take(':'); }
    bool Comma() { return Take(','); }

    bool EndObject() {
        return Take('}') && position_ == input_.size();
    }

    bool String(std::string& output) {
        output.clear();
        if (!Take('"')) {
            return false;
        }
        while (position_ < input_.size()) {
            const unsigned char ch = static_cast<unsigned char>(input_[position_++]);
            if (ch == '"') {
                return IsValidUtf8(output);
            }
            if (ch < 0x20) {
                return false;
            }
            if (ch != '\\') {
                output.push_back(static_cast<char>(ch));
                continue;
            }
            if (position_ >= input_.size()) {
                return false;
            }
            const char escaped = input_[position_++];
            switch (escaped) {
                case '"': output.push_back('"'); break;
                case '\\': output.push_back('\\'); break;
                case '/': output.push_back('/'); break;
                case 'b': output.push_back('\b'); break;
                case 'f': output.push_back('\f'); break;
                case 'n': output.push_back('\n'); break;
                case 'r': output.push_back('\r'); break;
                case 't': output.push_back('\t'); break;
                case 'u': {
                    std::uint32_t code_point = 0;
                    if (!ReadHexCodePoint(code_point)) {
                        return false;
                    }
                    if (code_point >= 0xD800 && code_point <= 0xDBFF) {
                        if (position_ + 6 > input_.size()
                            || input_[position_] != '\\'
                            || input_[position_ + 1] != 'u') {
                            return false;
                        }
                        position_ += 2;
                        std::uint32_t low = 0;
                        if (!ReadHexCodePoint(low) || low < 0xDC00 || low > 0xDFFF) {
                            return false;
                        }
                        code_point = 0x10000 + ((code_point - 0xD800) << 10) + (low - 0xDC00);
                    } else if (code_point >= 0xDC00 && code_point <= 0xDFFF) {
                        return false;
                    }
                    AppendCodePoint(code_point, output);
                    break;
                }
                default:
                    return false;
            }
        }
        return false;
    }

    bool Unsigned(std::uint64_t& output) {
        output = 0;
        if (position_ >= input_.size()
            || std::isdigit(static_cast<unsigned char>(input_[position_])) == 0) {
            return false;
        }
        if (input_[position_] == '0' && position_ + 1 < input_.size()
            && std::isdigit(static_cast<unsigned char>(input_[position_ + 1])) != 0) {
            return false;
        }
        while (position_ < input_.size()
            && std::isdigit(static_cast<unsigned char>(input_[position_])) != 0) {
            const std::uint64_t digit = static_cast<std::uint64_t>(input_[position_] - '0');
            if (output > (std::numeric_limits<std::uint64_t>::max() - digit) / 10) {
                return false;
            }
            output = output * 10 + digit;
            ++position_;
        }
        return true;
    }

    bool Boolean(bool& output) {
        if (input_.substr(position_, 4) == "true") {
            position_ += 4;
            output = true;
            return true;
        }
        if (input_.substr(position_, 5) == "false") {
            position_ += 5;
            output = false;
            return true;
        }
        return false;
    }

    bool StringArray(std::vector<std::string>& output) {
        output.clear();
        if (!Take('[')) {
            return false;
        }
        if (Take(']')) {
            return true;
        }
        while (output.size() < 128) {
            std::string value;
            if (!String(value)) {
                return false;
            }
            output.push_back(std::move(value));
            if (Take(']')) {
                return true;
            }
            if (!Comma()) {
                return false;
            }
        }
        return false;
    }

private:
    bool Take(char expected) {
        if (position_ >= input_.size() || input_[position_] != expected) {
            return false;
        }
        ++position_;
        return true;
    }

    bool ReadHexCodePoint(std::uint32_t& output) {
        if (position_ + 4 > input_.size()) {
            return false;
        }
        output = 0;
        for (std::size_t index = 0; index < 4; ++index) {
            const unsigned char ch = static_cast<unsigned char>(input_[position_++]);
            if (!IsHexDigit(ch)) {
                return false;
            }
            output = (output << 4)
                | (std::isdigit(ch) != 0
                    ? static_cast<std::uint32_t>(ch - '0')
                    : static_cast<std::uint32_t>((ch & 0xDF) - 'A' + 10));
        }
        return true;
    }

    std::string_view input_;
    std::size_t position_ = 0;
};

struct ManagementPayload {
    std::uint64_t version = 0;
    std::string type;
    std::string certificate_id;
    std::string authority_id;
    std::uint64_t policy_epoch = 0;
    std::string issuer_root_key_id;
    std::string subject_management_id;
    std::string subject_name;
    std::string subject_public_key;
    std::string subject_key_id;
    std::string not_before;
    std::string not_after;
    std::vector<std::string> allowed_products;
    std::vector<std::string> allowed_namespaces;
    std::uint64_t max_seller_lifetime_seconds = 0;
    std::uint64_t max_customer_lifetime_seconds = 0;
    bool allow_permanent_customer_licenses = false;
};

struct SellerPayload {
    std::uint64_t version = 0;
    std::string type;
    std::string certificate_id;
    std::string authority_id;
    std::uint64_t policy_epoch = 0;
    std::string issuer_credential_id;
    std::string issuer_key_id;
    std::string subject_seller_id;
    std::string subject_name;
    std::string subject_public_key;
    std::string subject_key_id;
    std::string not_before;
    std::string not_after;
    std::vector<std::string> allowed_products;
    std::vector<std::string> allowed_namespaces;
    std::uint64_t max_customer_lifetime_seconds = 0;
    bool allow_permanent_customer_licenses = false;
};

struct LicensePayload {
    std::uint64_t version = 0;
    std::string type;
    std::string license_id;
    std::string issuer_certificate_id;
    std::string issuer_key_id;
    std::string product_code;
    std::string machine_code_namespace;
    std::string machine_code;
    std::string issued_at;
    std::string expires_at;
};

bool ParseManagementPayload(std::string_view json, ManagementPayload& output) {
    StrictJsonReader reader(json);
    return reader.BeginObject()
        && reader.Field("version") && reader.Colon() && reader.Unsigned(output.version)
        && reader.Comma() && reader.Field("type") && reader.Colon() && reader.String(output.type)
        && reader.Comma() && reader.Field("certificateId") && reader.Colon() && reader.String(output.certificate_id)
        && reader.Comma() && reader.Field("authorityId") && reader.Colon() && reader.String(output.authority_id)
        && reader.Comma() && reader.Field("policyEpoch") && reader.Colon() && reader.Unsigned(output.policy_epoch)
        && reader.Comma() && reader.Field("issuerRootKeyId") && reader.Colon() && reader.String(output.issuer_root_key_id)
        && reader.Comma() && reader.Field("subjectManagementId") && reader.Colon() && reader.String(output.subject_management_id)
        && reader.Comma() && reader.Field("subjectName") && reader.Colon() && reader.String(output.subject_name)
        && reader.Comma() && reader.Field("subjectPublicKey") && reader.Colon() && reader.String(output.subject_public_key)
        && reader.Comma() && reader.Field("subjectKeyId") && reader.Colon() && reader.String(output.subject_key_id)
        && reader.Comma() && reader.Field("notBeforeUtc") && reader.Colon() && reader.String(output.not_before)
        && reader.Comma() && reader.Field("notAfterUtc") && reader.Colon() && reader.String(output.not_after)
        && reader.Comma() && reader.Field("allowedProductCodes") && reader.Colon() && reader.StringArray(output.allowed_products)
        && reader.Comma() && reader.Field("allowedNamespaces") && reader.Colon() && reader.StringArray(output.allowed_namespaces)
        && reader.Comma() && reader.Field("maxSellerLifetimeSeconds") && reader.Colon() && reader.Unsigned(output.max_seller_lifetime_seconds)
        && reader.Comma() && reader.Field("maxCustomerLifetimeSeconds") && reader.Colon() && reader.Unsigned(output.max_customer_lifetime_seconds)
        && reader.Comma() && reader.Field("allowPermanentCustomerLicenses") && reader.Colon()
        && reader.Boolean(output.allow_permanent_customer_licenses)
        && reader.EndObject();
}

bool ParseSellerPayload(std::string_view json, SellerPayload& output) {
    StrictJsonReader reader(json);
    return reader.BeginObject()
        && reader.Field("version") && reader.Colon() && reader.Unsigned(output.version)
        && reader.Comma() && reader.Field("type") && reader.Colon() && reader.String(output.type)
        && reader.Comma() && reader.Field("certificateId") && reader.Colon() && reader.String(output.certificate_id)
        && reader.Comma() && reader.Field("authorityId") && reader.Colon() && reader.String(output.authority_id)
        && reader.Comma() && reader.Field("policyEpoch") && reader.Colon() && reader.Unsigned(output.policy_epoch)
        && reader.Comma() && reader.Field("issuerCredentialId") && reader.Colon() && reader.String(output.issuer_credential_id)
        && reader.Comma() && reader.Field("issuerKeyId") && reader.Colon() && reader.String(output.issuer_key_id)
        && reader.Comma() && reader.Field("subjectSellerId") && reader.Colon() && reader.String(output.subject_seller_id)
        && reader.Comma() && reader.Field("subjectName") && reader.Colon() && reader.String(output.subject_name)
        && reader.Comma() && reader.Field("subjectPublicKey") && reader.Colon() && reader.String(output.subject_public_key)
        && reader.Comma() && reader.Field("subjectKeyId") && reader.Colon() && reader.String(output.subject_key_id)
        && reader.Comma() && reader.Field("notBeforeUtc") && reader.Colon() && reader.String(output.not_before)
        && reader.Comma() && reader.Field("notAfterUtc") && reader.Colon() && reader.String(output.not_after)
        && reader.Comma() && reader.Field("allowedProductCodes") && reader.Colon() && reader.StringArray(output.allowed_products)
        && reader.Comma() && reader.Field("allowedNamespaces") && reader.Colon() && reader.StringArray(output.allowed_namespaces)
        && reader.Comma() && reader.Field("maxCustomerLifetimeSeconds") && reader.Colon() && reader.Unsigned(output.max_customer_lifetime_seconds)
        && reader.Comma() && reader.Field("allowPermanentCustomerLicenses") && reader.Colon()
        && reader.Boolean(output.allow_permanent_customer_licenses)
        && reader.EndObject();
}

bool ParseLicensePayload(std::string_view json, LicensePayload& output) {
    StrictJsonReader reader(json);
    return reader.BeginObject()
        && reader.Field("version") && reader.Colon() && reader.Unsigned(output.version)
        && reader.Comma() && reader.Field("type") && reader.Colon() && reader.String(output.type)
        && reader.Comma() && reader.Field("licenseId") && reader.Colon() && reader.String(output.license_id)
        && reader.Comma() && reader.Field("issuerCertificateId") && reader.Colon() && reader.String(output.issuer_certificate_id)
        && reader.Comma() && reader.Field("issuerKeyId") && reader.Colon() && reader.String(output.issuer_key_id)
        && reader.Comma() && reader.Field("productCode") && reader.Colon() && reader.String(output.product_code)
        && reader.Comma() && reader.Field("machineCodeNamespace") && reader.Colon() && reader.String(output.machine_code_namespace)
        && reader.Comma() && reader.Field("machineCode") && reader.Colon() && reader.String(output.machine_code)
        && reader.Comma() && reader.Field("issuedAtUtc") && reader.Colon() && reader.String(output.issued_at)
        && reader.Comma() && reader.Field("expiresAtUtc") && reader.Colon() && reader.String(output.expires_at)
        && reader.EndObject();
}

bool IsCanonicalGuid(std::string_view value) {
    if (value.size() != 36 || value[8] != '-' || value[13] != '-'
        || value[18] != '-' || value[23] != '-') {
        return false;
    }
    for (std::size_t index = 0; index < value.size(); ++index) {
        if (index == 8 || index == 13 || index == 18 || index == 23) {
            continue;
        }
        const unsigned char ch = static_cast<unsigned char>(value[index]);
        if (std::isdigit(ch) == 0 && (ch < 'a' || ch > 'f')) {
            return false;
        }
    }
    return true;
}

bool IsValidMachineCode(std::string_view value) {
    return value.size() == 23
        && value.substr(0, 3) == "HA-"
        && std::all_of(value.begin() + 3, value.end(), [](unsigned char ch) {
            return std::isdigit(ch) != 0 || (ch >= 'A' && ch <= 'F');
        });
}

bool HasControlCharacter(std::string_view value) {
    return std::any_of(value.begin(), value.end(), [](unsigned char ch) {
        return ch < 0x20 || ch == 0x7F;
    });
}

std::size_t Utf16Length(std::string_view value) {
    std::size_t length = 0;
    for (std::size_t index = 0; index < value.size();) {
        const unsigned char first = static_cast<unsigned char>(value[index]);
        if (first <= 0x7F) {
            ++index;
            ++length;
        } else if (first >= 0xC2 && first <= 0xDF) {
            index += 2;
            ++length;
        } else if (first >= 0xE0 && first <= 0xEF) {
            index += 3;
            ++length;
        } else if (first >= 0xF0 && first <= 0xF4) {
            index += 4;
            length += 2;
        } else {
            return std::numeric_limits<std::size_t>::max();
        }
    }
    return length;
}

bool EqualAsciiInsensitive(std::string_view left, std::string_view right) {
    if (left.size() != right.size()) {
        return false;
    }
    for (std::size_t index = 0; index < left.size(); ++index) {
        const unsigned char a = static_cast<unsigned char>(left[index]);
        const unsigned char b = static_cast<unsigned char>(right[index]);
        if (std::tolower(a) != std::tolower(b)) {
            return false;
        }
    }
    return true;
}

bool ValidateStringList(
    const std::vector<std::string>& values,
    std::size_t maximum_length,
    bool case_insensitive) {
    if (values.empty()) {
        return false;
    }
    for (const std::string& value : values) {
        if (value.empty() || Utf16Length(value) > maximum_length
            || HasControlCharacter(value) || !IsValidUtf8(value)) {
            return false;
        }
    }
    for (std::size_t left = 0; left < values.size(); ++left) {
        for (std::size_t right = left + 1; right < values.size(); ++right) {
            if ((case_insensitive && EqualAsciiInsensitive(values[left], values[right]))
                || (!case_insensitive && values[left] == values[right])) {
                return false;
            }
        }
    }
    return true;
}

bool IsValidKeyId(std::string_view value) {
    return value.size() == 64
        && std::all_of(value.begin(), value.end(), [](unsigned char ch) {
            return IsHexDigit(ch);
        });
}

bool ParseTwoDigits(std::string_view value, std::size_t position, int& output) {
    if (position + 2 > value.size()
        || std::isdigit(static_cast<unsigned char>(value[position])) == 0
        || std::isdigit(static_cast<unsigned char>(value[position + 1])) == 0) {
        return false;
    }
    output = (value[position] - '0') * 10 + (value[position + 1] - '0');
    return true;
}

bool ParseCredentialTimestamp(std::string_view value, std::uint64_t& ticks) {
    if (value.size() < 20 || value[4] != '-' || value[7] != '-'
        || value[10] != 'T' || value[13] != ':' || value[16] != ':') {
        return false;
    }
    int year_high = 0;
    int year_low = 0;
    int month = 0;
    int day = 0;
    int hour = 0;
    int minute = 0;
    int second = 0;
    if (!ParseTwoDigits(value, 0, year_high) || !ParseTwoDigits(value, 2, year_low)
        || !ParseTwoDigits(value, 5, month) || !ParseTwoDigits(value, 8, day)
        || !ParseTwoDigits(value, 11, hour) || !ParseTwoDigits(value, 14, minute)
        || !ParseTwoDigits(value, 17, second)) {
        return false;
    }
    std::size_t position = 19;
    std::uint64_t fractional_ticks = 0;
    if (position < value.size() && value[position] == '.') {
        ++position;
        std::size_t digits = 0;
        while (position < value.size()
            && std::isdigit(static_cast<unsigned char>(value[position])) != 0) {
            if (digits >= 7) {
                return false;
            }
            fractional_ticks = fractional_ticks * 10 + static_cast<std::uint64_t>(value[position] - '0');
            ++digits;
            ++position;
        }
        if (digits == 0) {
            return false;
        }
        while (digits < 7) {
            fractional_ticks *= 10;
            ++digits;
        }
    }

    if (position + 1 == value.size() && value[position] == 'Z') {
        ++position;
    } else if (position + 6 == value.size() && value[position] == '+'
        && value[position + 3] == ':') {
        int offset_hours = 0;
        int offset_minutes = 0;
        if (!ParseTwoDigits(value, position + 1, offset_hours)
            || !ParseTwoDigits(value, position + 4, offset_minutes)
            || offset_hours != 0 || offset_minutes != 0) {
            return false;
        }
        position += 6;
    } else {
        return false;
    }
    if (position != value.size()) {
        return false;
    }

    SYSTEMTIME system_time{};
    system_time.wYear = static_cast<WORD>(year_high * 100 + year_low);
    system_time.wMonth = static_cast<WORD>(month);
    system_time.wDay = static_cast<WORD>(day);
    system_time.wHour = static_cast<WORD>(hour);
    system_time.wMinute = static_cast<WORD>(minute);
    system_time.wSecond = static_cast<WORD>(second);
    FILETIME file_time{};
    if (SystemTimeToFileTime(&system_time, &file_time) == 0) {
        return false;
    }
    ULARGE_INTEGER raw{};
    raw.LowPart = file_time.dwLowDateTime;
    raw.HighPart = file_time.dwHighDateTime;
    if (raw.QuadPart > std::numeric_limits<std::uint64_t>::max() - fractional_ticks) {
        return false;
    }
    ticks = raw.QuadPart + fractional_ticks;
    return true;
}

std::uint64_t CurrentFileTimeTicks() {
    FILETIME file_time{};
    GetSystemTimeAsFileTime(&file_time);
    ULARGE_INTEGER raw{};
    raw.LowPart = file_time.dwLowDateTime;
    raw.HighPart = file_time.dwHighDateTime;
    return raw.QuadPart;
}

bool IsWithinClockSkew(std::uint64_t not_before, std::uint64_t now) {
    constexpr std::uint64_t skew_ticks = kClockSkewSeconds * kTicksPerSecond;
    return not_before <= now || not_before - now <= skew_ticks;
}

bool IsDurationWithin(
    std::uint64_t start,
    std::uint64_t end,
    std::uint64_t maximum_seconds) {
    if (end <= start || maximum_seconds > kMaximumCredentialLifetimeSeconds) {
        return false;
    }
    return end - start <= maximum_seconds * kTicksPerSecond;
}

bool IsProductPermission(
    const std::vector<std::string>& values,
    std::string_view product_code) {
    return std::any_of(values.begin(), values.end(), [product_code](const std::string& value) {
        return EqualAsciiInsensitive(value, product_code);
    });
}

bool IsNamespacePermission(
    const std::vector<std::string>& values,
    std::string_view machine_code_namespace) {
    return std::find(values.begin(), values.end(), machine_code_namespace) != values.end();
}

bool LoadRootSpki(std::vector<unsigned char>& root_spki) {
    if (!DecodeStandardBase64(kRootPublicKeySpkiBase64, root_spki)) {
        return false;
    }
    std::string key_id;
    return ComputeSpkiKeyId(root_spki, key_id)
        && EqualAsciiInsensitive(key_id, kRootKeyId);
}

bool ValidateManagement(
    const ManagementPayload& payload,
    std::uint64_t now,
    std::uint64_t& not_before,
    std::uint64_t& not_after) {
    if (payload.version != 1 || payload.type != "management-cert"
        || !IsCanonicalGuid(payload.certificate_id)
        || !IsCanonicalGuid(payload.subject_management_id)
        || payload.authority_id != kAuthorityId
        || payload.policy_epoch != kPolicyEpoch
        || !EqualAsciiInsensitive(payload.issuer_root_key_id, kRootKeyId)
        || payload.subject_name.empty() || Utf16Length(payload.subject_name) > 96
        || HasControlCharacter(payload.subject_name)
        || !IsValidKeyId(payload.issuer_root_key_id)
        || !IsValidKeyId(payload.subject_key_id)
        || payload.max_seller_lifetime_seconds == 0
        || payload.max_customer_lifetime_seconds == 0
        || payload.max_seller_lifetime_seconds > kMaximumCredentialLifetimeSeconds
        || payload.max_customer_lifetime_seconds > kMaximumCredentialLifetimeSeconds
        || payload.allow_permanent_customer_licenses
        || !ValidateStringList(payload.allowed_products, 96, true)
        || !ValidateStringList(payload.allowed_namespaces, 160, false)) {
        return false;
    }
    std::vector<unsigned char> subject_spki;
    if (!DecodeCanonicalBase64Url(payload.subject_public_key, subject_spki, kMaxSegmentLength)) {
        return false;
    }
    std::string subject_key_id;
    if (!ComputeSpkiKeyId(subject_spki, subject_key_id)
        || !EqualAsciiInsensitive(subject_key_id, payload.subject_key_id)) {
        return false;
    }
    BCRYPT_KEY_HANDLE subject_key = nullptr;
    if (!ImportP256Spki(subject_spki, subject_key)) {
        return false;
    }
    BCryptDestroyKey(subject_key);
    if (!ParseCredentialTimestamp(payload.not_before, not_before)
        || !ParseCredentialTimestamp(payload.not_after, not_after)
        || !IsWithinClockSkew(not_before, now)
        || not_after <= now
        || !IsDurationWithin(not_before, not_after, kMaximumCredentialLifetimeSeconds)) {
        return false;
    }
    return true;
}

bool ValidateSeller(
    const SellerPayload& payload,
    const ManagementPayload& management,
    std::uint64_t management_not_before,
    std::uint64_t management_not_after,
    std::uint64_t now,
    std::uint64_t& not_before,
    std::uint64_t& not_after) {
    if (payload.version != 1 || payload.type != "seller-cert"
        || !IsCanonicalGuid(payload.certificate_id)
        || !IsCanonicalGuid(payload.issuer_credential_id)
        || !IsCanonicalGuid(payload.subject_seller_id)
        || payload.authority_id != management.authority_id
        || payload.policy_epoch != management.policy_epoch
        || payload.issuer_credential_id != management.subject_management_id
        || !EqualAsciiInsensitive(payload.issuer_key_id, management.subject_key_id)
        || payload.subject_name.empty() || Utf16Length(payload.subject_name) > 96
        || HasControlCharacter(payload.subject_name)
        || !IsValidKeyId(payload.issuer_key_id)
        || !IsValidKeyId(payload.subject_key_id)
        || payload.max_customer_lifetime_seconds == 0
        || payload.max_customer_lifetime_seconds > management.max_customer_lifetime_seconds
        || payload.allow_permanent_customer_licenses
        || !ValidateStringList(payload.allowed_products, 96, true)
        || !ValidateStringList(payload.allowed_namespaces, 160, false)
        || (!IsProductPermission(payload.allowed_products, "HeroAcademyTrainer")
            && !IsProductPermission(payload.allowed_products, "DiplomacyTrainerDll"))) {
        return false;
    }
    for (const std::string& product : payload.allowed_products) {
        if (!IsProductPermission(management.allowed_products, product)) {
            return false;
        }
    }
    for (const std::string& machine_code_namespace : payload.allowed_namespaces) {
        if (!IsNamespacePermission(management.allowed_namespaces, machine_code_namespace)) {
            return false;
        }
    }
    std::vector<unsigned char> subject_spki;
    if (!DecodeCanonicalBase64Url(payload.subject_public_key, subject_spki, kMaxSegmentLength)) {
        return false;
    }
    std::string subject_key_id;
    if (!ComputeSpkiKeyId(subject_spki, subject_key_id)
        || !EqualAsciiInsensitive(subject_key_id, payload.subject_key_id)) {
        return false;
    }
    BCRYPT_KEY_HANDLE subject_key = nullptr;
    if (!ImportP256Spki(subject_spki, subject_key)) {
        return false;
    }
    BCryptDestroyKey(subject_key);
    if (!ParseCredentialTimestamp(payload.not_before, not_before)
        || !ParseCredentialTimestamp(payload.not_after, not_after)
        || !IsWithinClockSkew(not_before, now)
        || not_after <= now
        || not_before < management_not_before
        || not_after > management_not_after
        || !IsDurationWithin(not_before, not_after, management.max_seller_lifetime_seconds)) {
        return false;
    }
    return true;
}

bool ValidateLicense(
    const LicensePayload& payload,
    const SellerPayload& seller,
    const ManagementPayload& management,
    std::uint64_t seller_not_before,
    std::uint64_t seller_not_after,
    std::uint64_t management_not_before,
    std::uint64_t management_not_after,
    std::string_view machine_code,
    std::uint64_t now) {
    const SponsorProductPolicy* policy = FindSponsorProductPolicy(payload.product_code);
    if (payload.version != 1 || payload.type != "customer-license"
        || !IsCanonicalGuid(payload.license_id)
        || !IsCanonicalGuid(payload.issuer_certificate_id)
        || !IsValidKeyId(payload.issuer_key_id)
        || policy == nullptr
        || payload.machine_code_namespace != kMachineCodeNamespace
        || !IsValidMachineCode(payload.machine_code)
        || !IsValidMachineCode(machine_code)
        || payload.machine_code != machine_code
        || payload.issuer_certificate_id != seller.certificate_id
        || !EqualAsciiInsensitive(payload.issuer_key_id, seller.subject_key_id)
        || !IsProductPermission(seller.allowed_products, payload.product_code)
        || !IsProductPermission(management.allowed_products, payload.product_code)
        || !IsNamespacePermission(seller.allowed_namespaces, payload.machine_code_namespace)
        || !IsNamespacePermission(management.allowed_namespaces, payload.machine_code_namespace)) {
        return false;
    }
    std::uint64_t issued_at = 0;
    std::uint64_t expires_at = 0;
    if (!ParseCredentialTimestamp(payload.issued_at, issued_at)
        || !ParseCredentialTimestamp(payload.expires_at, expires_at)
        || !IsWithinClockSkew(issued_at, now)
        || issued_at < seller_not_before
        || issued_at < management_not_before
        || expires_at <= issued_at
        || expires_at <= now
        || expires_at > seller_not_after
        || expires_at > management_not_after
        || !IsDurationWithin(issued_at, expires_at, seller.max_customer_lifetime_seconds)
        || !IsDurationWithin(issued_at, expires_at, management.max_customer_lifetime_seconds)) {
        return false;
    }
    return true;
}

bool SplitUkl2Envelope(
    std::string_view value,
    std::array<std::string_view, 7>& segments) {
    if (value.empty() || value.size() > kMaxEnvelopeLength || value != TrimAscii(value)) {
        return false;
    }
    std::size_t segment_index = 0;
    std::size_t start = 0;
    while (true) {
        const std::size_t separator = value.find('.', start);
        const std::size_t end = separator == std::string_view::npos ? value.size() : separator;
        if (segment_index >= segments.size()) {
            return false;
        }
        segments[segment_index++] = value.substr(start, end - start);
        if (separator == std::string_view::npos) {
            break;
        }
        start = separator + 1;
    }
    if (segment_index != segments.size() || segments[0] != kUkl2Marker) {
        return false;
    }
    for (std::size_t index = 1; index < segments.size(); ++index) {
        if (segments[index].empty() || segments[index].size() > kMaxSegmentLength) {
            return false;
        }
        std::vector<unsigned char> ignored;
        if (!DecodeCanonicalBase64Url(segments[index], ignored, kMaxSegmentLength)) {
            return false;
        }
    }
    return true;
}

}  // namespace

bool IsUkl2ActivationKey(std::string_view activation_key) {
    const std::size_t separator = activation_key.find('.');
    return (separator == std::string_view::npos
            ? activation_key
            : activation_key.substr(0, separator)) == kUkl2Marker;
}

SponsorActivationState VerifyUkl2ActivationKey(
    std::string_view machine_code,
    std::string_view activation_key) {
    std::array<std::string_view, 7> segments{};
    if (!SplitUkl2Envelope(activation_key, segments)) {
        return InvalidState(std::string(machine_code), "Sponsor key format is invalid");
    }

    std::vector<unsigned char> root_spki;
    std::vector<unsigned char> management_json_bytes;
    std::vector<unsigned char> management_signature;
    std::vector<unsigned char> seller_json_bytes;
    std::vector<unsigned char> seller_signature;
    std::vector<unsigned char> license_json_bytes;
    std::vector<unsigned char> license_signature;
    if (!LoadRootSpki(root_spki)
        || !DecodeCanonicalBase64Url(segments[1], license_json_bytes, kMaxSegmentLength)
        || !DecodeCanonicalBase64Url(segments[2], license_signature, kMaxSegmentLength)
        || !DecodeCanonicalBase64Url(segments[3], seller_json_bytes, kMaxSegmentLength)
        || !DecodeCanonicalBase64Url(segments[4], seller_signature, kMaxSegmentLength)
        || !DecodeCanonicalBase64Url(segments[5], management_json_bytes, kMaxSegmentLength)
        || !DecodeCanonicalBase64Url(segments[6], management_signature, kMaxSegmentLength)) {
        return InvalidState(std::string(machine_code), "Sponsor key format is invalid");
    }

    const std::string management_json(management_json_bytes.begin(), management_json_bytes.end());
    const std::string seller_json(seller_json_bytes.begin(), seller_json_bytes.end());
    const std::string license_json(license_json_bytes.begin(), license_json_bytes.end());
    ManagementPayload management;
    SellerPayload seller;
    LicensePayload license;
    if (!ParseManagementPayload(management_json, management)
        || !ParseSellerPayload(seller_json, seller)
        || !ParseLicensePayload(license_json, license)) {
        return InvalidState(std::string(machine_code), "Sponsor key content is invalid");
    }

    const std::uint64_t now = CurrentFileTimeTicks();
    std::uint64_t management_not_before = 0;
    std::uint64_t management_not_after = 0;
    std::uint64_t seller_not_before = 0;
    std::uint64_t seller_not_after = 0;
    if (!VerifyDomainSignature(kManagementMarker, segments[5], management_signature, root_spki)
        || !ValidateManagement(
               management,
               now,
               management_not_before,
               management_not_after)) {
        return InvalidState(std::string(machine_code), "Sponsor key management certificate is invalid");
    }

    std::vector<unsigned char> management_spki;
    std::vector<unsigned char> seller_spki;
    if (!DecodeCanonicalBase64Url(management.subject_public_key, management_spki, kMaxSegmentLength)
        || !DecodeCanonicalBase64Url(seller.subject_public_key, seller_spki, kMaxSegmentLength)
        || !VerifyDomainSignature(kSellerMarker, segments[3], seller_signature, management_spki)
        || !ValidateSeller(
               seller,
               management,
               management_not_before,
               management_not_after,
               now,
               seller_not_before,
               seller_not_after)) {
        return InvalidState(std::string(machine_code), "Sponsor key seller certificate is invalid");
    }

    if (!VerifyDomainSignature(kUkl2Marker, segments[1], license_signature, seller_spki)
        || !ValidateLicense(
               license,
               seller,
               management,
               seller_not_before,
               seller_not_after,
               management_not_before,
               management_not_after,
               machine_code,
               now)) {
        return InvalidState(std::string(machine_code), "Sponsor key signature or content is invalid");
    }

    const SponsorProductPolicy* policy = FindSponsorProductPolicy(license.product_code);
    return SponsorActivationState{
        std::string(machine_code),
        true,
        std::string(policy->issuer_id),
        "Sponsor access is active",
        license.expires_at};
}

}  // namespace diplomacy
