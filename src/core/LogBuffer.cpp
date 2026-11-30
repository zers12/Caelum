#include "core/LogBuffer.h"
#include <Windows.h>
#include <cstdio>

namespace caelum::core {

LogBuffer::LogBuffer(size_t maxEntries) : m_maxEntries(maxEntries) {
    m_entries.reserve(128);
}

void LogBuffer::Add(LogSeverity severity, const std::string& category, const std::string& message) {
    if (m_entries.size() >= m_maxEntries) {
        if (m_entries.front().severity == LogSeverity::Error && m_errorCount > 0) {
            --m_errorCount;
        }
        m_entries.erase(m_entries.begin());
    }

    LogEntry entry;
    entry.severity = severity;
    entry.timestamp = CurrentTimeString();
    entry.category = category;
    entry.message = message;
    m_entries.push_back(std::move(entry));

    if (severity == LogSeverity::Error) {
        ++m_errorCount;
    }
}

void LogBuffer::AddInfo(const std::string& category, const std::string& message) {
    Add(LogSeverity::Info, category, message);
}

void LogBuffer::AddWarning(const std::string& category, const std::string& message) {
    Add(LogSeverity::Warning, category, message);
}

void LogBuffer::AddError(const std::string& category, const std::string& message) {
    Add(LogSeverity::Error, category, message);
}

void LogBuffer::Clear() {
    m_entries.clear();
    m_errorCount = 0;
}

std::string LogBuffer::CurrentTimeString() {
    SYSTEMTIME st = {};
    GetLocalTime(&st);
    char buf[32] = {};
    std::snprintf(buf, sizeof(buf), "%02u:%02u:%02u.%03u", st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
    return std::string(buf);
}

} // namespace caelum::core
