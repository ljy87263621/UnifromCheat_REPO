#include "diplomacy/logger.h"

#include <sstream>

#include "diplomacy/json_util.h"

namespace diplomacy {
namespace {
constexpr std::size_t kMaxLogEntries = 256;
}

void Logger::Info(std::string message) {
    Push("info", std::move(message));
}

void Logger::Warn(std::string message) {
    Push("warn", std::move(message));
}

void Logger::Error(std::string message) {
    Push("error", std::move(message));
}

std::vector<LogEntry> Logger::Tail(std::uint64_t after) const {
    std::lock_guard lock(mutex_);
    std::vector<LogEntry> result;
    for (const auto& entry : entries_) {
        if (entry.sequence > after) {
            result.push_back(entry);
        }
    }
    return result;
}

std::string Logger::TailJson(std::uint64_t after) const {
    const auto entries = Tail(after);
    const std::uint64_t next = NextSequence();
    std::ostringstream out;
    out << "{\"entries\":[";
    for (std::size_t index = 0; index < entries.size(); ++index) {
        if (index != 0) {
            out << ',';
        }
        out << "{\"sequence\":" << entries[index].sequence
            << ",\"level\":" << JsonString(entries[index].level)
            << ",\"message\":" << JsonString(entries[index].message)
            << '}';
    }
    out << "],\"next\":" << next << '}';
    return out.str();
}

std::uint64_t Logger::NextSequence() const {
    std::lock_guard lock(mutex_);
    return next_sequence_;
}

void Logger::Push(std::string level, std::string message) {
    std::lock_guard lock(mutex_);
    entries_.push_back(LogEntry{next_sequence_++, std::move(level), std::move(message)});
    if (entries_.size() > kMaxLogEntries) {
        entries_.erase(entries_.begin(), entries_.begin() + static_cast<std::ptrdiff_t>(entries_.size() - kMaxLogEntries));
    }
}

}  // namespace diplomacy
