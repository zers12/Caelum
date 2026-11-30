#pragma once

#include "core/MathTypes.h"
#include "model/AuthoringActions.h"
#include <cstdint>

namespace caelum::render {

class ViewportCamera {
public:
    ViewportCamera();

    void Reset();
    void Update(
        const model::ViewportInputState& input,
        bool singleCloudMode,
        float singleCloudTargetAltitudeMeters,
        float deltaSeconds,
        uint32_t viewportWidth,
        uint32_t viewportHeight);

    const core::Float3& GetPositionMeters() const { return m_activePos; }
    const core::CameraRayBasis& GetRayBasis() const { return m_rayBasis; }
    const core::Mat4& GetPrevViewProj() const { return m_prevViewProj; }

private:
    core::Float3 m_freePos{0.0f, 380.0f, -2400.0f};
    float m_freeYawRad = 0.0f;
    float m_freePitchRad = 0.22f;

    float m_orbitYawRad = 0.45f;
    float m_orbitPitchRad = -0.06f;
    float m_orbitDistanceMeters = 4600.0f;

    core::Float3 m_activePos{0.0f, 380.0f, -2400.0f};
    core::CameraRayBasis m_rayBasis{};
    core::Mat4 m_viewProj{};
    core::Mat4 m_prevViewProj{};
    bool m_firstFrame = true;
};

} // namespace caelum::render
