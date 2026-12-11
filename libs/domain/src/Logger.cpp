#include "ft/domain/Logger.h"

#include <chrono>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <sstream>

namespace ft::domain {

namespace {

std::string currentTimestamp() {
    const auto now = std::chrono::system_clock::now();
    const std::time_t nowTime = std::chrono::system_clock::to_time_t(now);
    std::tm localTm{};
#if defined(_WIN32)
    localtime_s(&localTm, &nowTime);
#else
    localtime_r(&nowTime, &localTm);
#endif
    std::ostringstream oss;
    oss << std::put_time(&localTm, "%H:%M:%S");
    return oss.str();
}

} // namespace

std::mutex& Logger::mutex() {
    static std::mutex m;
    return m;
}

std::vector<LogSink>& Logger::sinks() {
    static std::vector<LogSink> s;
    return s;
}

void Logger::addSink(LogSink sink) {
    std::lock_guard<std::mutex> lock(mutex());
    sinks().push_back(std::move(sink));
}

std::string Logger::categoryTag(LogCategory category) {
    switch (category) {
        case LogCategory::APP: return "APP";
        case LogCategory::CMD: return "CMD";
        case LogCategory::NET: return "NET";
        case LogCategory::BT:  return "BT ";
        case LogCategory::UI:  return "UI ";
    }
    return "APP";
}

std::string Logger::levelTag(LogLevel level) {
    switch (level) {
        case LogLevel::Info:  return "INFO";
        case LogLevel::Warn:  return "WARN";
        case LogLevel::Error: return "ERR ";
    }
    return "INFO";
}

std::string Logger::formatEntry(const LogEntry& entry) {
    return "[" + entry.timestamp + "] [" + categoryTag(entry.category) + "] [" +
           levelTag(entry.level) + "] " + entry.message;
}

void Logger::log(LogCategory category, LogLevel level, const std::string& message) {
    LogEntry entry;
    entry.timestamp = currentTimestamp();
    entry.category = category;
    entry.level = level;
    entry.message = message;

    std::vector<LogSink> snapshot;
    {
        std::lock_guard<std::mutex> lock(mutex());
        snapshot = sinks();
    }

    const std::string formatted = formatEntry(entry);
    std::clog << formatted << '\n';

    for (const auto& sink : snapshot) {
        if (sink) {
            sink(entry);
        }
    }
}

} // namespace ft::domain
