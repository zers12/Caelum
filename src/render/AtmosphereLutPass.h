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
#include <cstdint>
#include <filesystem>
#include <memory>

namespace caelum::render {

class AtmosphereLutPass {
public:
    static constexpr uint32_t kTransmittanceWidth = 256;
    static constexpr uint32_t kTransmittanceHeight = 64;
    static constexpr uint32_t kMultiScatterDim = 32;
    static constexpr uint32_t kSkyViewWidth = 192;
    static constexpr uint32_t kSkyViewHeight = 108;

    void Initialize(
        rhi::IDevice& device,
        const shader::IShaderCompiler& compiler,
        const std::filesystem::path& shaderDir,
        core::LogBuffer& log);

    void Shutdown();

    bool ReloadShaders(
        rhi::IDevice& device,
        const shader::IShaderCompiler& compiler,
        const std::filesystem::path& shaderDir,
        core::LogBuffer& log);

    void DispatchLutsAndSkyBackground(
        rhi::ICommandContext& cmd,
        uint32_t frameIndex,
        const model::AtmosphereSunParams& atmosphere,
        const core::Float3& cameraPosMeters,
        const core::CameraRayBasis& rayBasis,
        rhi::ITexture& outSceneHdr);

    rhi::ITexture& GetTransmittanceLut() { return *m_transmittanceLut; }
    rhi::ITexture& GetSkyViewLut() { return *m_skyViewLut; }

private:
    std::unique_ptr<rhi::ITexture> m_transmittanceLut;
    std::unique_ptr<rhi::ITexture> m_multiScatterLut;
    std::unique_ptr<rhi::ITexture> m_skyViewLut;

    std::unique_ptr<rhi::IConstantBuffer> m_transmittanceCb;
    std::unique_ptr<rhi::IConstantBuffer> m_multiScatterCb;
    std::unique_ptr<rhi::IConstantBuffer> m_skyViewCb;
    std::unique_ptr<rhi::IConstantBuffer> m_skyBackgroundCb;

    std::unique_ptr<rhi::IComputePipeline> m_transmittancePipeline;
    std::unique_ptr<rhi::IComputePipeline> m_multiScatterPipeline;
    std::unique_ptr<rhi::IComputePipeline> m_skyViewPipeline;
    std::unique_ptr<rhi::IComputePipeline> m_skyBackgroundPipeline;
};

} // namespace caelum::render
