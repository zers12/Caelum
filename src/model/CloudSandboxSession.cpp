#include "model/CloudSandboxSession.h"

namespace caelum::model {

void CloudSandboxSession::EnterSingleCloudMode() {
    if (m_mode == PreviewMode::SingleCloudSandbox) {
        return;
    }
    m_workingCopy = m_sceneState;
    m_mode = PreviewMode::SingleCloudSandbox;
    m_snapshotGpuWeather = true;
}

void CloudSandboxSession::ApplyToScene() {
    if (m_mode != PreviewMode::SingleCloudSandbox) {
        return;
    }
    m_sceneState = m_workingCopy;
    m_mode = PreviewMode::NormalCloudscape;
    m_commitGpuWeather = true;
}

void CloudSandboxSession::Discard() {
    if (m_mode != PreviewMode::SingleCloudSandbox) {
        return;
    }
    m_workingCopy = m_sceneState;
    m_mode = PreviewMode::NormalCloudscape;
    m_discardGpuWeather = true;
}

CloudDocumentState& CloudSandboxSession::MutableActiveState() {
    return (m_mode == PreviewMode::SingleCloudSandbox) ? m_workingCopy : m_sceneState;
}

const CloudDocumentState& CloudSandboxSession::ActiveState() const {
    return (m_mode == PreviewMode::SingleCloudSandbox) ? m_workingCopy : m_sceneState;
}

bool CloudSandboxSession::ConsumeSnapshotGpuWeatherRequest() {
    const bool v = m_snapshotGpuWeather;
    m_snapshotGpuWeather = false;
    return v;
}

bool CloudSandboxSession::ConsumeCommitGpuWeatherRequest() {
    const bool v = m_commitGpuWeather;
    m_commitGpuWeather = false;
    return v;
}

bool CloudSandboxSession::ConsumeDiscardGpuWeatherRequest() {
    const bool v = m_discardGpuWeather;
    m_discardGpuWeather = false;
    return v;
}

} // namespace caelum::model
