#pragma once

#include "core/LogBuffer.h"
#include "model/AuthoringActions.h"
#include "model/CloudSandboxSession.h"
#include "ui/TutorialController.h"
#include "ui/UiTextureHandle.h"
#include <cstdint>
#include <string>
#include <vector>

namespace caelum::ui {

struct PassTimingView {
    std::string name;
    float milliseconds = 0.0f;
};

struct AuthoringUiContext {
    model::CloudSandboxSession* sandbox = nullptr;
    TutorialController* tutorial = nullptr;
    core::LogBuffer* logBuffer = nullptr;

    UiTextureHandle viewportTexture;
    UiTextureHandle weatherMapPreviewTexture;

    std::string adapterNameUtf8;
    uint32_t renderWidth = 0;
    uint32_t renderHeight = 0;
    uint32_t raymarchWidth = 0;
    uint32_t raymarchHeight = 0;
    float totalGpuMs = 0.0f;
    std::vector<PassTimingView> passTimings;

    model::AuthoringActions actions;
};

} // namespace caelum::ui
