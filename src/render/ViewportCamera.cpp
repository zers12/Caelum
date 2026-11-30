#include "render/ViewportCamera.h"
#include <algorithm>
#include <cmath>

namespace caelum::render {

ViewportCamera::ViewportCamera() {
    Reset();
}

void ViewportCamera::Reset() {
    m_freePos = core::Float3{0.0f, 380.0f, -2400.0f};
    m_freeYawRad = 0.0f;
    m_freePitchRad = 0.22f;

    m_orbitYawRad = 0.45f;
    m_orbitPitchRad = -0.06f;
    m_orbitDistanceMeters = 4600.0f;
    m_firstFrame = true;
}

void ViewportCamera::Update(
    const model::ViewportInputState& input,
    bool singleCloudMode,
    float singleCloudTargetAltitudeMeters,
    float deltaSeconds,
    uint32_t viewportWidth,
    uint32_t viewportHeight) {
    m_prevViewProj = m_viewProj;

    const float lookSens = 0.0038f;
    core::Float3 eyePos{};
    core::Float3 targetPos{};

    if (!singleCloudMode) {
        if (input.hovered && input.rightMouseDown) {
            m_freeYawRad += input.mouseDelta.x * lookSens;
            m_freePitchRad = core::ClampFloat(m_freePitchRad - input.mouseDelta.y * lookSens, -1.48f, 1.48f);
        }

        const float cosP = std::cos(m_freePitchRad);
        const core::Float3 forward = core::NormalizeFloat3(core::Float3{
            std::sin(m_freeYawRad) * cosP,
            std::sin(m_freePitchRad),
            std::cos(m_freeYawRad) * cosP
        });
        const core::Float3 right = core::NormalizeFloat3(core::Float3{std::cos(m_freeYawRad), 0.0f, -std::sin(m_freeYawRad)});

        const float baseSpeed = input.shiftDown ? 2600.0f : 680.0f;
        m_freePos.x += (forward.x * input.moveForward + right.x * input.moveRight) * baseSpeed * deltaSeconds;
        m_freePos.y += (forward.y * input.moveForward + input.moveUp) * baseSpeed * deltaSeconds;
        m_freePos.z += (forward.z * input.moveForward + right.z * input.moveRight) * baseSpeed * deltaSeconds;
        if (input.hovered && std::abs(input.mouseWheel) > 0.001f) {
            m_freePos.x += forward.x * input.mouseWheel * 260.0f;
            m_freePos.y += forward.y * input.mouseWheel * 260.0f;
            m_freePos.z += forward.z * input.mouseWheel * 260.0f;
        }
        m_freePos.y = std::max(m_freePos.y, 15.0f);

        eyePos = m_freePos;
        targetPos = core::Float3{eyePos.x + forward.x * 100.0f, eyePos.y + forward.y * 100.0f, eyePos.z + forward.z * 100.0f};
    } else {
        const bool orbiting = input.hovered && ((input.altDown && input.leftMouseDown) || input.rightMouseDown);
        if (orbiting) {
            m_orbitYawRad += input.mouseDelta.x * lookSens * 1.15f;
            m_orbitPitchRad = core::ClampFloat(m_orbitPitchRad - input.mouseDelta.y * lookSens, -1.35f, 1.25f);
        }
        if (input.hovered && std::abs(input.mouseWheel) > 0.001f) {
            m_orbitDistanceMeters = core::ClampFloat(m_orbitDistanceMeters * (1.0f - input.mouseWheel * 0.11f), 900.0f, 16000.0f);
        }

        targetPos = core::Float3{0.0f, singleCloudTargetAltitudeMeters, 0.0f};
        const float cosP = std::cos(m_orbitPitchRad);
        const core::Float3 offset{
            std::sin(m_orbitYawRad) * cosP * m_orbitDistanceMeters,
            -std::sin(m_orbitPitchRad) * m_orbitDistanceMeters,
            -std::cos(m_orbitYawRad) * cosP * m_orbitDistanceMeters
        };
        eyePos = core::Float3{
            targetPos.x + offset.x,
            std::max(targetPos.y + offset.y, 25.0f),
            targetPos.z + offset.z
        };
    }

    m_activePos = eyePos;

    const float aspect = static_cast<float>(std::max(viewportWidth, 1u)) / static_cast<float>(std::max(viewportHeight, 1u));
    const float fovYRad = core::DegreesToRadians(60.0f);
    const float tanHalfFov = std::tan(fovYRad * 0.5f);

    const core::Float3 fwd = core::NormalizeFloat3(core::Float3{targetPos.x - eyePos.x, targetPos.y - eyePos.y, targetPos.z - eyePos.z});
    const core::Float3 worldUp = (std::abs(fwd.y) > 0.999f) ? core::Float3{0.0f, 0.0f, 1.0f} : core::Float3{0.0f, 1.0f, 0.0f};
    const core::Float3 right = core::NormalizeFloat3(core::CrossFloat3(worldUp, fwd));
    const core::Float3 up = core::NormalizeFloat3(core::CrossFloat3(fwd, right));

    m_rayBasis.forward = fwd;
    m_rayBasis.rightScaled = core::Float3{right.x * tanHalfFov * aspect, right.y * tanHalfFov * aspect, right.z * tanHalfFov * aspect};
    m_rayBasis.upScaled = core::Float3{up.x * tanHalfFov, up.y * tanHalfFov, up.z * tanHalfFov};

    const DirectX::XMVECTOR vEye = DirectX::XMVectorSet(eyePos.x, eyePos.y, eyePos.z, 1.0f);
    const DirectX::XMVECTOR vAt = DirectX::XMVectorSet(targetPos.x, targetPos.y, targetPos.z, 1.0f);
    const DirectX::XMVECTOR vUp = DirectX::XMVectorSet(worldUp.x, worldUp.y, worldUp.z, 0.0f);
    const DirectX::XMMATRIX view = DirectX::XMMatrixLookAtLH(vEye, vAt, vUp);
    const DirectX::XMMATRIX proj = DirectX::XMMatrixPerspectiveFovLH(fovYRad, aspect, 10.0f, 120000.0f);
    m_viewProj = core::StoreRowMajor(DirectX::XMMatrixMultiply(view, proj));

    if (m_firstFrame) {
        m_prevViewProj = m_viewProj;
        m_firstFrame = false;
    }
}

} // namespace caelum::render
