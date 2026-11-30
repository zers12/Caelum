#pragma once

#include <filesystem>
#include <string>
#include <unordered_map>

namespace caelum::shader {

class ShaderHotReloader {
public:
    ShaderHotReloader() = default;

    void Initialize(const std::filesystem::path& shaderDirectory);
    bool PollModifiedFiles(float deltaSeconds);
    void RequestManualReload() { m_manualReloadRequested = true; }

    const std::filesystem::path& GetShaderDirectory() const { return m_shaderDir; }

private:
    void ScanTimestamps(bool detectChanges, bool& outChanged);

    std::filesystem::path m_shaderDir;
    std::unordered_map<std::wstring, std::filesystem::file_time_type> m_timestamps;
    float m_accumulatedSeconds = 0.0f;
    bool m_manualReloadRequested = false;
};

} // namespace caelum::shader
