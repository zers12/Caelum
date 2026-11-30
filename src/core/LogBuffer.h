#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace caelum::core {

enum class LogSeverity : uint8_t {
    Info = 0,
    Warning,
    Error
};

struct LogEntry {
    LogSeverity severity = LogSeverity::Info;
    std::string timestamp;
    std::string category;
    std::string message;
};

class LogBuffer {
public:
    explicit LogBuffer(size_t maxEntries = 512);

    void Add(LogSeverity severity, const std::string& category, const std::string& message);
    void AddInfo(const std::string& category, const std::string& message);
    void AddWarning(const std::string& category, const std::string& message);
    void AddError(const std::string& category, const std::string& message);
    void Clear();

    const std::vector<LogEntry>& GetEntries() const { return m_entries; }
    uint32_t GetErrorCount() const { return m_errorCount; }

private:
    static std::string CurrentTimeString();

    size_t m_maxEntries = 512;
    std::vector<LogEntry> m_entries;
    uint32_t m_errorCount = 0;
};

} // namespace caelum::core
