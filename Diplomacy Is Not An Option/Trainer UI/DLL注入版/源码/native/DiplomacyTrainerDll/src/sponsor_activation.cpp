#include "diplomacy/sponsor_activation.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <cwctype>
#include <string>
#include <string_view>
#include <vector>

#include <winsock2.h>
#include <windows.h>
#include <bcrypt.h>
#include <iphlpapi.h>
#include <wincrypt.h>

#include "diplomacy/json_util.h"
#include "diplomacy/ukl2_verifier.h"

namespace diplomacy {

namespace {

constexpr SponsorProductPolicy kMasterProductPolicy{
    "HeroAcademyTrainer",
    "master",
    SponsorProductKind::kMasterShared,
    SponsorActivationScope::kAllTrainers,
};

constexpr SponsorProductPolicy kGameProductPolicy{
    "DiplomacyTrainerDll",
    "game",
    SponsorProductKind::kGameSpecific,
    SponsorActivationScope::kSingleTrainer,
};

}  // namespace

const SponsorProductPolicy* FindSponsorProductPolicy(std::string_view product_code) {
    for (const SponsorProductPolicy* policy : {&kMasterProductPolicy, &kGameProductPolicy}) {
        if (product_code == policy->product_code) {
            return policy;
        }
    }
    return nullptr;
}

bool IsSponsorProductForIssuer(std::string_view product_code, std::string_view issuer_id) {
    const SponsorProductPolicy* policy = FindSponsorProductPolicy(product_code);
    return policy != nullptr && policy->issuer_id == issuer_id;
}

namespace {

constexpr std::string_view kMachineCodeNamespace = "HeroAcademyTrainer/mac/v1";
constexpr std::size_t kMaxActivationKeyLength = 8192;
constexpr ULONG kEcdsaPublicP256Magic = 0x31534345;

enum class SponsorIssuer {
    kNone,
    kMaster,
    kGame,
};

constexpr std::array<unsigned char, 64> kMasterPublicKeyCoordinates = {
    0x17, 0x64, 0x1D, 0x11, 0x38, 0x07, 0x90, 0xC5,
    0x99, 0x92, 0xE7, 0x33, 0xD1, 0x35, 0xAF, 0x58,
    0x19, 0x5E, 0xBD, 0xDD, 0x2A, 0xAB, 0xB2, 0xCC,
    0xD7, 0xCA, 0x5F, 0x05, 0x1E, 0x36, 0x65, 0xD5,
    0x3E, 0x0B, 0x21, 0xC6, 0x77, 0xA3, 0x0F, 0xDA,
    0xBE, 0xB8, 0x4F, 0x8D, 0x67, 0x57, 0x8F, 0xB3,
    0x89, 0x1D, 0x05, 0x63, 0x8C, 0x34, 0x42, 0x69,
    0x76, 0xFB, 0x70, 0x1C, 0x9A, 0x8E, 0x80, 0x0F,
};

constexpr std::array<unsigned char, 64> kGamePublicKeyCoordinates = {
    0x7B, 0x40, 0x29, 0x62, 0xE9, 0xB1, 0x29, 0x77,
    0x2E, 0xDC, 0x85, 0x4C, 0x2C, 0x99, 0xF5, 0x6A,
    0x39, 0xDA, 0x6B, 0x56, 0xC3, 0xEC, 0xFE, 0xF1,
    0x72, 0x6D, 0x1E, 0x63, 0xDD, 0x33, 0x87, 0xC0,
    0xDA, 0x72, 0xC4, 0x85, 0x8C, 0xA7, 0x3F, 0x67,
    0x4A, 0x88, 0xAB, 0x6A, 0x98, 0xFC, 0x88, 0x44,
    0xEC, 0x79, 0xF9, 0x2F, 0x3C, 0x0F, 0xB5, 0xBC,
    0x8C, 0xF4, 0xB2, 0x9D, 0x7A, 0xB4, 0x58, 0xEA,
};

struct SponsorIssuerConfig {
    SponsorIssuer issuer;
    const SponsorProductPolicy& product_policy;
    std::wstring_view storage_directory;
    std::wstring_view storage_file_name;
    const std::array<unsigned char, 64>& public_key_coordinates;
};

const SponsorIssuerConfig kMasterIssuer{
    SponsorIssuer::kMaster,
    kMasterProductPolicy,
    L"HeroAcademyTrainer",
    L"activation.key",
    kMasterPublicKeyCoordinates,
};

const SponsorIssuerConfig kGameIssuer{
    SponsorIssuer::kGame,
    kGameProductPolicy,
    L"DiplomacyTrainer",
    L"sponsor-game.key",
    kGamePublicKeyCoordinates,
};

struct EccPublicKeyBlob {
    ULONG magic;
    ULONG key_size;
    std::array<unsigned char, 64> coordinates;
};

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

std::wstring LocalAppDataRoot() {
    const DWORD required = GetEnvironmentVariableW(L"LOCALAPPDATA", nullptr, 0);
    if (required == 0) {
        return {};
    }
    std::wstring root(required, L'\0');
    const DWORD written = GetEnvironmentVariableW(L"LOCALAPPDATA", root.data(), required);
    if (written == 0 || written >= required) {
        return {};
    }
    root.resize(written);
    return root;
}

const SponsorIssuerConfig* FindIssuerForProductCode(std::string_view product_code) {
    if (FindSponsorProductPolicy(product_code) == nullptr) {
        return nullptr;
    }
    for (const SponsorIssuerConfig* issuer : {&kMasterIssuer, &kGameIssuer}) {
        if (IsSponsorProductForIssuer(product_code, issuer->product_policy.issuer_id)) {
            return issuer;
        }
    }
    return nullptr;
}

const SponsorIssuerConfig* FindIssuerById(std::string_view issuer_id) {
    for (const SponsorIssuerConfig* issuer : {&kMasterIssuer, &kGameIssuer}) {
        if (issuer_id == issuer->product_policy.issuer_id) {
            return issuer;
        }
    }
    return nullptr;
}

std::wstring ActivationDirectoryPath(const SponsorIssuerConfig& issuer) {
    std::wstring root = LocalAppDataRoot();
    if (root.empty()) {
        return {};
    }
    if (root.back() != L'\\' && root.back() != L'/') {
        root.push_back(L'\\');
    }
    root += issuer.storage_directory;
    return root;
}

std::wstring ActivationKeyPath(const SponsorIssuerConfig& issuer) {
    std::wstring directory = ActivationDirectoryPath(issuer);
    if (directory.empty()) {
        return {};
    }
    directory += L"\\";
    directory += issuer.storage_file_name;
    return directory;
}

bool EnsureActivationDirectory(const SponsorIssuerConfig& issuer) {
    const std::wstring directory = ActivationDirectoryPath(issuer);
    if (directory.empty()) {
        return false;
    }
    if (CreateDirectoryW(directory.c_str(), nullptr) != 0) {
        return true;
    }
    return GetLastError() == ERROR_ALREADY_EXISTS;
}

bool ReadActivationKey(const SponsorIssuerConfig& issuer, std::string& key, std::string& error) {
    key.clear();
    const std::wstring path = ActivationKeyPath(issuer);
    if (path.empty()) {
        error = "LocalAppData is unavailable";
        return false;
    }
    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        const DWORD code = GetLastError();
        if (code == ERROR_FILE_NOT_FOUND || code == ERROR_PATH_NOT_FOUND) {
            return true;
        }
        error = "Unable to read sponsor activation";
        return false;
    }

    LARGE_INTEGER size{};
    const bool size_ok = GetFileSizeEx(file, &size) != 0
        && size.QuadPart >= 0
        && static_cast<unsigned long long>(size.QuadPart) <= kMaxActivationKeyLength;
    if (!size_ok) {
        CloseHandle(file);
        error = "Sponsor activation file is invalid";
        return false;
    }

    key.resize(static_cast<std::size_t>(size.QuadPart));
    DWORD read = 0;
    const BOOL read_ok = key.empty() || ReadFile(file, key.data(), static_cast<DWORD>(key.size()), &read, nullptr);
    CloseHandle(file);
    if (read_ok == 0 || read != key.size()) {
        key.clear();
        error = "Unable to read sponsor activation";
        return false;
    }
    key = TrimAscii(key);
    return true;
}

bool WriteActivationKey(const SponsorIssuerConfig& issuer, std::string_view key, std::string& error) {
    if (!EnsureActivationDirectory(issuer)) {
        error = "Unable to create sponsor activation directory";
        return false;
    }
    const std::wstring path = ActivationKeyPath(issuer);
    if (path.empty()) {
        error = "LocalAppData is unavailable";
        return false;
    }
    const std::wstring temporary = path + L".new-" + std::to_wstring(GetCurrentProcessId());
    HANDLE file = CreateFileW(temporary.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        error = "Unable to save sponsor activation";
        return false;
    }

    DWORD written = 0;
    const BOOL write_ok = WriteFile(file, key.data(), static_cast<DWORD>(key.size()), &written, nullptr);
    const BOOL flush_ok = write_ok != 0 && written == key.size() && FlushFileBuffers(file) != 0;
    CloseHandle(file);
    if (flush_ok == 0) {
        DeleteFileW(temporary.c_str());
        error = "Unable to save sponsor activation";
        return false;
    }
    if (MoveFileExW(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) == 0) {
        DeleteFileW(temporary.c_str());
        error = "Unable to save sponsor activation";
        return false;
    }
    return true;
}

bool IsBlockedAdapterText(std::wstring_view value) {
    std::wstring lower(value);
    std::transform(lower.begin(), lower.end(), lower.begin(), [](wchar_t ch) {
        return static_cast<wchar_t>(std::towlower(ch));
    });
    for (const wchar_t* marker : {L"virtual", L"vmware", L"hyper-v", L"virtualbox", L"tunnel", L"tap", L"vpn", L"wsl"}) {
        if (lower.find(marker) != std::wstring::npos) {
            return true;
        }
    }
    return false;
}

std::string Hex(const unsigned char* bytes, std::size_t count) {
    constexpr char digits[] = "0123456789ABCDEF";
    std::string result;
    result.reserve(count * 2);
    for (std::size_t index = 0; index < count; ++index) {
        result.push_back(digits[(bytes[index] >> 4) & 0x0F]);
        result.push_back(digits[bytes[index] & 0x0F]);
    }
    return result;
}

bool Sha256(std::string_view input, std::array<unsigned char, 32>& output) {
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    BCRYPT_HASH_HANDLE hash = nullptr;
    ULONG object_length = 0;
    ULONG written = 0;
    if (BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0
        || BCryptGetProperty(algorithm, BCRYPT_OBJECT_LENGTH, reinterpret_cast<PUCHAR>(&object_length), sizeof(object_length), &written, 0) < 0) {
        if (algorithm != nullptr) {
            BCryptCloseAlgorithmProvider(algorithm, 0);
        }
        return false;
    }
    std::vector<unsigned char> object(object_length);
    const NTSTATUS create = BCryptCreateHash(algorithm, &hash, object.data(), static_cast<ULONG>(object.size()), nullptr, 0, 0);
    const NTSTATUS update = create < 0
        ? create
        : BCryptHashData(hash, reinterpret_cast<PUCHAR>(const_cast<char*>(input.data())), static_cast<ULONG>(input.size()), 0);
    const NTSTATUS finish = update < 0 ? update : BCryptFinishHash(hash, output.data(), static_cast<ULONG>(output.size()), 0);
    if (hash != nullptr) {
        BCryptDestroyHash(hash);
    }
    BCryptCloseAlgorithmProvider(algorithm, 0);
    return finish >= 0;
}

bool TryGetMachineCode(std::string& machine_code, std::string& error) {
    machine_code.clear();
    ULONG size = 0;
    const ULONG first = GetAdaptersAddresses(AF_UNSPEC, 0, nullptr, nullptr, &size);
    if (first != ERROR_BUFFER_OVERFLOW || size == 0) {
        error = "Unable to enumerate network adapters";
        return false;
    }
    std::vector<unsigned char> buffer(size);
    auto* adapters = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buffer.data());
    if (GetAdaptersAddresses(AF_UNSPEC, 0, nullptr, adapters, &size) != NO_ERROR) {
        error = "Unable to enumerate network adapters";
        return false;
    }

    std::vector<std::string> mac_addresses;
    for (auto* adapter = adapters; adapter != nullptr; adapter = adapter->Next) {
        if (adapter->IfType == IF_TYPE_SOFTWARE_LOOPBACK
            || adapter->IfType == IF_TYPE_TUNNEL
            || adapter->IfType == 0
            || adapter->PhysicalAddressLength != 6) {
            continue;
        }
        const std::wstring description = adapter->Description == nullptr ? L"" : adapter->Description;
        const std::wstring friendly_name = adapter->FriendlyName == nullptr ? L"" : adapter->FriendlyName;
        if (IsBlockedAdapterText(description) || IsBlockedAdapterText(friendly_name)) {
            continue;
        }
        mac_addresses.push_back(Hex(adapter->PhysicalAddress, adapter->PhysicalAddressLength));
    }
    if (mac_addresses.empty()) {
        error = "No eligible physical network adapter was found";
        return false;
    }
    std::sort(mac_addresses.begin(), mac_addresses.end());
    mac_addresses.erase(std::unique(mac_addresses.begin(), mac_addresses.end()), mac_addresses.end());

    std::array<unsigned char, 32> hash{};
    if (!Sha256(std::string(kMachineCodeNamespace) + "|" + mac_addresses.front(), hash)) {
        error = "Unable to create sponsor machine code";
        return false;
    }
    machine_code = "HA-" + Hex(hash.data(), 10);
    return true;
}

bool DecodeBase64Url(std::string_view value, std::vector<unsigned char>& decoded) {
    if (value.empty() || value.size() > kMaxActivationKeyLength) {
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
    DWORD length = 0;
    if (CryptStringToBinaryA(base64.c_str(), static_cast<DWORD>(base64.size()), CRYPT_STRING_BASE64, nullptr, &length, nullptr, nullptr) == 0) {
        return false;
    }
    decoded.resize(length);
    return CryptStringToBinaryA(base64.c_str(), static_cast<DWORD>(base64.size()), CRYPT_STRING_BASE64, decoded.data(), &length, nullptr, nullptr) != 0;
}

bool ReadDerLength(const std::vector<unsigned char>& input, std::size_t& position, std::size_t& length) {
    if (position >= input.size()) {
        return false;
    }
    const unsigned char first = input[position++];
    if ((first & 0x80) == 0) {
        length = first;
        return position + length <= input.size();
    }
    const std::size_t count = first & 0x7F;
    if (count == 0 || count > sizeof(std::size_t) || position + count > input.size()) {
        return false;
    }
    length = 0;
    for (std::size_t index = 0; index < count; ++index) {
        length = (length << 8) | input[position++];
    }
    return length >= 128 && position + length <= input.size();
}

bool CopyDerInteger(const std::vector<unsigned char>& input, std::size_t& position, std::array<unsigned char, 64>& signature, std::size_t offset) {
    if (position >= input.size() || input[position++] != 0x02) {
        return false;
    }
    std::size_t length = 0;
    if (!ReadDerLength(input, position, length) || length == 0 || length > 33 || position + length > input.size()) {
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

bool DecodeDerSignature(const std::vector<unsigned char>& der, std::array<unsigned char, 64>& raw) {
    raw.fill(0);
    std::size_t position = 0;
    if (position >= der.size() || der[position++] != 0x30) {
        return false;
    }
    std::size_t sequence_length = 0;
    if (!ReadDerLength(der, position, sequence_length) || position + sequence_length != der.size()) {
        return false;
    }
    const std::size_t end = position + sequence_length;
    return CopyDerInteger(der, position, raw, 0)
        && CopyDerInteger(der, position, raw, 32)
        && position == end;
}

bool VerifySignature(
    std::string_view payload_segment,
    const std::vector<unsigned char>& der_signature,
    const SponsorIssuerConfig& issuer) {
    std::array<unsigned char, 32> hash{};
    std::array<unsigned char, 64> signature{};
    if (!Sha256(payload_segment, hash) || !DecodeDerSignature(der_signature, signature)) {
        return false;
    }
    EccPublicKeyBlob blob{kEcdsaPublicP256Magic, 32, issuer.public_key_coordinates};
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    BCRYPT_KEY_HANDLE key = nullptr;
    const NTSTATUS open = BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_ECDSA_P256_ALGORITHM, nullptr, 0);
    const NTSTATUS imported = open < 0
        ? open
        : BCryptImportKeyPair(
            algorithm,
            nullptr,
            BCRYPT_ECCPUBLIC_BLOB,
            &key,
            reinterpret_cast<PUCHAR>(&blob),
            sizeof(blob),
            0);
    const NTSTATUS verified = imported < 0
        ? imported
        : BCryptVerifySignature(
            key,
            nullptr,
            hash.data(),
            static_cast<ULONG>(hash.size()),
            signature.data(),
            static_cast<ULONG>(signature.size()),
            0);
    if (key != nullptr) {
        BCryptDestroyKey(key);
    }
    if (algorithm != nullptr) {
        BCryptCloseAlgorithmProvider(algorithm, 0);
    }
    return verified >= 0;
}

bool IsValidMachineCode(std::string_view value) {
    return value.size() == 23
        && value.substr(0, 3) == "HA-"
        && std::all_of(value.begin() + 3, value.end(), [](unsigned char ch) {
            return std::isxdigit(ch) != 0 && (std::isdigit(ch) != 0 || std::isupper(ch) != 0);
        });
}

bool ReadTwoDigits(std::string_view value, std::size_t position, int& output) {
    if (position + 2 > value.size()
        || std::isdigit(static_cast<unsigned char>(value[position])) == 0
        || std::isdigit(static_cast<unsigned char>(value[position + 1])) == 0) {
        return false;
    }
    output = (value[position] - '0') * 10 + (value[position + 1] - '0');
    return true;
}

bool ParseUtcTimestamp(std::string_view value, std::uint64_t& ticks) {
    if (value.size() < 20
        || value[4] != '-'
        || value[7] != '-'
        || (value[10] != 'T' && value[10] != 't')
        || value[13] != ':'
        || value[16] != ':') {
        return false;
    }
    int year_high = 0;
    int year_low = 0;
    int month = 0;
    int day = 0;
    int hour = 0;
    int minute = 0;
    int second = 0;
    if (!ReadTwoDigits(value, 0, year_high) || !ReadTwoDigits(value, 2, year_low)
        || !ReadTwoDigits(value, 5, month) || !ReadTwoDigits(value, 8, day)
        || !ReadTwoDigits(value, 11, hour) || !ReadTwoDigits(value, 14, minute)
        || !ReadTwoDigits(value, 17, second)) {
        return false;
    }
    std::size_t position = 19;
    std::uint64_t fractional_ticks = 0;
    if (position < value.size() && value[position] == '.') {
        ++position;
        std::size_t digits = 0;
        while (position < value.size() && std::isdigit(static_cast<unsigned char>(value[position])) != 0) {
            if (digits < 7) {
                fractional_ticks = fractional_ticks * 10 + static_cast<std::uint64_t>(value[position] - '0');
            }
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

    int offset_minutes = 0;
    if (position < value.size() && (value[position] == 'Z' || value[position] == 'z')) {
        ++position;
    } else if (position + 6 == value.size() && (value[position] == '+' || value[position] == '-') && value[position + 3] == ':') {
        int offset_hours = 0;
        int offset_remainder = 0;
        if (!ReadTwoDigits(value, position + 1, offset_hours) || !ReadTwoDigits(value, position + 4, offset_remainder)
            || offset_hours > 23 || offset_remainder > 59) {
            return false;
        }
        offset_minutes = offset_hours * 60 + offset_remainder;
        if (value[position] == '-') {
            offset_minutes = -offset_minutes;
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
    const std::int64_t offset_ticks = static_cast<std::int64_t>(offset_minutes) * 60 * 10'000'000;
    const std::int64_t base_ticks = static_cast<std::int64_t>(raw.QuadPart);
    if ((offset_ticks > 0 && base_ticks < offset_ticks) || (offset_ticks < 0 && base_ticks > INT64_MAX + offset_ticks)) {
        return false;
    }
    ticks = static_cast<std::uint64_t>(base_ticks - offset_ticks) + fractional_ticks;
    return true;
}

bool JsonValueIsNull(std::string_view json, std::string_view key) {
    const std::string needle = "\"" + std::string(key) + "\"";
    const std::size_t key_position = json.find(needle);
    if (key_position == std::string_view::npos) {
        return false;
    }
    const std::size_t colon = json.find(':', key_position + needle.size());
    if (colon == std::string_view::npos) {
        return false;
    }
    std::size_t position = colon + 1;
    while (position < json.size() && std::isspace(static_cast<unsigned char>(json[position])) != 0) {
        ++position;
    }
    return json.substr(position, 4) == "null";
}

SponsorActivationState InvalidState(std::string machine_code, std::string message) {
    return SponsorActivationState{std::move(machine_code), false, {}, std::move(message), {}};
}

SponsorActivationState VerifyActivationKey(std::string_view machine_code, std::string_view activation_key) {
    const std::string trimmed_key = TrimAscii(activation_key);
    if (IsUkl2ActivationKey(activation_key) || IsUkl2ActivationKey(trimmed_key)) {
        // UKL2 has its own strict envelope rules.  A failed chain must never
        // be reinterpreted as the legacy two-segment format.
        return VerifyUkl2ActivationKey(machine_code, activation_key);
    }
    const std::string& key = trimmed_key;
    if (key.empty()) {
        return InvalidState(std::string(machine_code), "Sponsor key is required");
    }
    if (key.size() > kMaxActivationKeyLength) {
        return InvalidState(std::string(machine_code), "Sponsor key format is invalid");
    }
    const std::size_t separator = key.find('.');
    if (separator == std::string::npos || separator == 0 || separator + 1 >= key.size() || key.find('.', separator + 1) != std::string::npos) {
        return InvalidState(std::string(machine_code), "Sponsor key format is invalid");
    }
    const std::string_view payload_segment(key.data(), separator);
    const std::string_view signature_segment(key.data() + separator + 1, key.size() - separator - 1);
    std::vector<unsigned char> payload_bytes;
    std::vector<unsigned char> signature;
    if (!DecodeBase64Url(payload_segment, payload_bytes) || !DecodeBase64Url(signature_segment, signature)) {
        return InvalidState(std::string(machine_code), "Sponsor key format is invalid");
    }
    const std::string payload(payload_bytes.begin(), payload_bytes.end());
    const std::string product_code = ExtractJsonString(payload, "productCode");
    const SponsorIssuerConfig* issuer = FindIssuerForProductCode(product_code);
    if (issuer == nullptr) {
        return InvalidState(std::string(machine_code), "Sponsor key product is invalid");
    }
    if (!VerifySignature(payload_segment, signature, *issuer)) {
        return InvalidState(std::string(machine_code), "Sponsor key signature is invalid");
    }
    const std::string licensed_machine_code = ExtractJsonString(payload, "machineCode");
    const std::string issued_at = ExtractJsonString(payload, "issuedAtUtc");
    const std::string expires_at = ExtractJsonString(payload, "expiresAtUtc");
    if (product_code != issuer->product_policy.product_code
        || !IsValidMachineCode(licensed_machine_code)
        || !IsValidMachineCode(machine_code)) {
        return InvalidState(std::string(machine_code), "Sponsor key content is invalid");
    }
    if (licensed_machine_code != machine_code) {
        return InvalidState(std::string(machine_code), "Sponsor key belongs to another computer");
    }
    std::uint64_t issued_ticks = 0;
    if (!ParseUtcTimestamp(issued_at, issued_ticks)) {
        return InvalidState(std::string(machine_code), "Sponsor key issue time is invalid");
    }
    if (expires_at.empty() && !JsonValueIsNull(payload, "expiresAtUtc")) {
        return InvalidState(std::string(machine_code), "Sponsor key expiry is invalid");
    }
    if (!expires_at.empty()) {
        std::uint64_t expires_ticks = 0;
        if (!ParseUtcTimestamp(expires_at, expires_ticks) || expires_ticks <= issued_ticks) {
            return InvalidState(std::string(machine_code), "Sponsor key expiry is invalid");
        }
        FILETIME now{};
        GetSystemTimeAsFileTime(&now);
        ULARGE_INTEGER now_ticks{};
        now_ticks.LowPart = now.dwLowDateTime;
        now_ticks.HighPart = now.dwHighDateTime;
        if (expires_ticks <= now_ticks.QuadPart) {
            return InvalidState(std::string(machine_code), "Sponsor key has expired");
        }
        return SponsorActivationState{
            std::string(machine_code), true, std::string(issuer->product_policy.issuer_id), "Sponsor access is active", expires_at};
    }
    return SponsorActivationState{
        std::string(machine_code), true, std::string(issuer->product_policy.issuer_id), "Sponsor access is active permanently", {}};
}

}  // namespace

SponsorActivationState SponsorActivation::GetCurrentState() const {
    std::string machine_code;
    std::string error;
    if (!TryGetMachineCode(machine_code, error)) {
        return InvalidState({}, error);
    }

    std::string master_key;
    std::string master_error;
    const bool master_read = ReadActivationKey(kMasterIssuer, master_key, master_error);
    SponsorActivationState master_state = InvalidState(machine_code, "Sponsor access is not unlocked");
    if (master_read && !master_key.empty()) {
        master_state = VerifyActivationKey(machine_code, master_key);
        if (master_state.active) {
            return master_state;
        }
    }

    std::string game_key;
    std::string game_error;
    const bool game_read = ReadActivationKey(kGameIssuer, game_key, game_error);
    SponsorActivationState game_state = InvalidState(machine_code, "Sponsor access is not unlocked");
    if (game_read && !game_key.empty()) {
        game_state = VerifyActivationKey(machine_code, game_key);
        if (game_state.active) {
            return game_state;
        }
    }

    if (!master_read) {
        return InvalidState(std::move(machine_code), master_error);
    }
    if (!game_read) {
        return InvalidState(std::move(machine_code), game_error);
    }
    if (!master_key.empty()) {
        return master_state;
    }
    if (!game_key.empty()) {
        return game_state;
    }
    return InvalidState(std::move(machine_code), "Sponsor access is not unlocked");
}

SponsorActivationState SponsorActivation::Activate(std::string_view activation_key) const {
    std::string machine_code;
    std::string error;
    if (!TryGetMachineCode(machine_code, error)) {
        return InvalidState({}, error);
    }
    const std::string supplied_key(activation_key);
    SponsorActivationState state = VerifyActivationKey(machine_code, supplied_key);
    if (!state.active) {
        return state;
    }
    const SponsorIssuerConfig* issuer = FindIssuerById(state.issuer);
    if (issuer == nullptr) {
        return InvalidState(std::move(machine_code), "Sponsor key issuer is invalid");
    }
    if (!WriteActivationKey(*issuer, TrimAscii(supplied_key), error)) {
        return InvalidState(std::move(machine_code), error);
    }
    return state;
}

std::string SponsorActivation::StatusJson() const {
    const SponsorActivationState state = GetCurrentState();
    std::string json = "{\"machineCode\":" + JsonString(state.machine_code)
        + ",\"active\":" + (state.active ? "true" : "false")
        + ",\"issuer\":" + JsonString(state.issuer)
        + ",\"message\":" + JsonString(state.message)
        + ",\"expiresAtUtc\":";
    if (state.expires_at_utc.empty()) {
        json += "null";
    } else {
        json += JsonString(state.expires_at_utc);
    }
    return json + "}";
}

}  // namespace diplomacy
