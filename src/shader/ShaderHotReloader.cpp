#include "shader/ShaderHotReloader.h"

namespace caelum::shader {

void ShaderHotReloader::Initialize(const std::filesystem::path& shaderDirectory) {
    m_shaderDir = shaderDirectory;
    m_timestamps.clear();
    bool dummy = false;
    ScanTimestamps(false, dummy);
}

bool ShaderHotReloader::PollModifiedFiles(float deltaSeconds) {
    if (m_manualReloadRequested) {
        m_manualReloadRequested = false;
        bool dummy = false;
        ScanTimestamps(false, dummy);
        return true;
    }

    m_accumulatedSeconds += deltaSeconds;
    if (m_accumulatedSeconds < 0.75f) {
        return false;
    }
    m_accumulatedSeconds = 0.0f;

    bool changed = false;
    ScanTimestamps(true, changed);
    return changed;
}

void ShaderHotReloader::ScanTimestamps(bool detectChanges, bool& outChanged) {
    outChanged = false;
    if (m_shaderDir.empty() || !std::filesystem::exists(m_shaderDir)) {
        return;
    }

    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator(m_shaderDir, ec)) {
        if (ec || !entry.is_regular_file(ec)) {
            continue;
        }
        const auto ext = entry.path().extension().wstring();
        if (ext != L".hlsl" && ext != L".hlsli") {
            continue;
        }
        const auto writeTime = entry.last_write_time(ec);
        if (ec) {
            continue;
        }
        const std::wstring key = entry.path().filename().wstring();
        auto it = m_timestamps.find(key);
        if (it == m_timestamps.end()) {
            m_timestamps[key] = writeTime;
            if (detectChanges) {
                outChanged = true;
            }
        } else if (it->second != writeTime) {
            it->second = writeTime;
            if (detectChanges) {
                outChanged = true;
            }
        }
    }
}

} // namespace caelum::shader
