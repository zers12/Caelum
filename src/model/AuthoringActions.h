#pragma once

#include "core/MathTypes.h"
#include <cstdint>

namespace caelum::model {

struct ViewportInputState {
    bool hovered = false;
    bool rightMouseDown = false;
    bool leftMouseDown = false;
    bool middleMouseDown = false;
    bool altDown = false;
    bool shiftDown = false;
    core::Float2 mouseDelta{};
    float mouseWheel = 0.0f;
    float moveForward = 0.0f;
    float moveRight = 0.0f;
    float moveUp = 0.0f;
};

struct AuthoringActions {
    bool requestGenerateBaseMap = false;
    bool hasWeatherBrushStroke = false;
    core::Float2 weatherBrushUv{};
    bool verticalProfileChanged = false;
    bool atmosphereChanged = false;
    bool cloudParamsChanged = false;
    bool requestReloadShaders = false;
    bool requestBakeVolume = false;
    bool requestResetDockLayout = false;
    bool requestResetCamera = false;
    uint32_t desiredViewportWidth = 1280;
    uint32_t desiredViewportHeight = 720;
    ViewportInputState viewportInput;
};

} // namespace caelum::model
