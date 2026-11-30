#pragma once

#include "core/LogBuffer.h"
#include "core/MathTypes.h"
#include "model/CloudAuthoringParams.h"
#include "rhi/ICommandContext.h"
#include "rhi/IComputePipeline.h"
#include "rhi/IConstantBuffer.h"
#include "rhi/IDevice.h"
#include "rhi/ITexture.h"
#include "shader/IShaderCompiler.h"
#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>

namespace caelum::render {

class CloudRaymarchPass {
public:
    void Initialize(
        rhi::IDevice& device,
        uint32_t fullWidth,
        uint32_t fullHeight,
        const shader::IShaderCompiler& compiler,
        const std::filesystem::path& shaderDir,
        core::LogBuffer& log);

    void Shutdown();

    void EnsureTargets(
        rhi::IDevice& device,
        uint32_t fullWidth,
        uint32_t fullHeight,
        model::RaymarchResolutionScale scale);

    bool ReloadShaders(
        rhi::IDevice& device,
        const shader::IShaderCompiler& compiler,
        const std::filesystem::path& shaderDir,
        core::LogBuffer& log);

    void ResetTemporalHistory() { m_historyValid = false; }

    void Dispatch(
        rhi::ICommandContext& cmd,
        uint32_t frameIndex,
        uint32_t monotonicFrameCounter,
        float windScrollMeters,
        bool singleCloudMode,
        const model::CloudDocumentState& state,
        const core::Float3& cameraPosMeters,
        const core::CameraRayBasis& rayBasis,
        const core::Mat4& prevViewProj,
        rhi::ITexture& weatherMap,
        rhi::ITexture& verticalProfileLut,
        rhi::ITexture& baseNoiseTexture,
        rhi::ITexture& detailNoiseTexture,
        rhi::ITexture& transmittanceLut,
        rhi::ITexture& skyViewLut,
        rhi::ITexture& inOutSceneHdr);

    uint32_t GetRaymarchWidth() const { return m_cloudRaw ? m_cloudRaw->GetWidth() : 0; }
    uint32_t GetRaymarchHeight() const { return m_cloudRaw ? m_cloudRaw->GetHeight() : 0; }

private:
    std::unique_ptr<rhi::ITexture> m_cloudRaw;
    std::unique_ptr<rhi::ITexture> m_cloudDepth;
    std::array<std::unique_ptr<rhi::ITexture>, 2> m_history;

    std::unique_ptr<rhi::IConstantBuffer> m_raymarchCb;
    std::unique_ptr<rhi::IConstantBuffer> m_compositeCb;

    std::unique_ptr<rhi::IComputePipeline> m_raymarchPipeline;
    std::unique_ptr<rhi::IComputePipeline> m_compositePipeline;

    uint32_t m_fullWidth = 0;
    uint32_t m_fullHeight = 0;
    model::RaymarchResolutionScale m_currentScale = model::RaymarchResolutionScale::Full;
    uint32_t m_historyReadIndex = 0;
    float m_prevWindScrollMeters = 0.0f;
    bool m_historyValid = false;
};

} // namespace caelum::render
