#pragma once

#include <functional>
#include <mutex>
#include <string>
#include <vector>

namespace ft::domain {

enum class LogCategory {
    APP,
    CMD,
    NET,
    BT,
    UI
};

enum class LogLevel {
    Info,
    Warn,
    Error
};

struct LogEntry {
    std::string timestamp;
    LogCategory category = LogCategory::APP;
    LogLevel level = LogLevel::Info;
    std::string message;
};

using LogSink = std::function<void(const LogEntry&)>;

class Logger {
public:
    static void addSink(LogSink sink);
    static void log(LogCategory category, LogLevel level, const std::string& message);
    static std::string categoryTag(LogCategory category);
    static std::string levelTag(LogLevel level);
    static std::string formatEntry(const LogEntry& entry);

private:
    static std::mutex& mutex();
    static std::vector<LogSink>& sinks();
};

} // namespace ft::domain
