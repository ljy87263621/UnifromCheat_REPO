#pragma once

#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

namespace diplomacy {

struct LogEntry {
    std::uint64_t sequence;
    std::string level;
    std::string message;
};

class Logger {
public:
    void Info(std::string message);
    void Warn(std::string message);
    void Error(std::string message);

    std::vector<LogEntry> Tail(std::uint64_t after) const;
    std::string TailJson(std::uint64_t after) const;
    std::uint64_t NextSequence() const;

private:
    void Push(std::string level, std::string message);

    mutable std::mutex mutex_;
    std::vector<LogEntry> entries_;
    std::uint64_t next_sequence_ = 1;
};

}  // namespace diplomacy
