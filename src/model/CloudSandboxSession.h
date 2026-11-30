#pragma once

#include "model/CloudAuthoringParams.h"
#include <cstdint>

namespace caelum::model {

enum class PreviewMode : uint8_t {
    NormalCloudscape = 0,
    SingleCloudSandbox = 1
};

class CloudSandboxSession {
public:
    CloudSandboxSession() = default;

    PreviewMode GetMode() const { return m_mode; }
    bool IsSingleCloudMode() const { return m_mode == PreviewMode::SingleCloudSandbox; }

    void EnterSingleCloudMode();
    void ApplyToScene();
    void Discard();

    CloudDocumentState& MutableActiveState();
    const CloudDocumentState& ActiveState() const;
    const CloudDocumentState& SceneState() const { return m_sceneState; }

    bool ConsumeSnapshotGpuWeatherRequest();
    bool ConsumeCommitGpuWeatherRequest();
    bool ConsumeDiscardGpuWeatherRequest();

private:
    PreviewMode m_mode = PreviewMode::NormalCloudscape;
    CloudDocumentState m_sceneState;
    CloudDocumentState m_workingCopy;

    bool m_snapshotGpuWeather = false;
    bool m_commitGpuWeather = false;
    bool m_discardGpuWeather = false;
};

} // namespace caelum::model
