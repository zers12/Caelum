#pragma once

#include "core/LogBuffer.h"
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

class BloomPass {
public:
    static constexpr uint32_t kMipCount = 4;

    void Initialize(
        rhi::IDevice& device,
        uint32_t fullWidth,
        uint32_t fullHeight,
        const shader::IShaderCompiler& compiler,
        const std::filesystem::path& shaderDir,
        core::LogBuffer& log);

    void Shutdown();

    void EnsureTargets(rhi::IDevice& device, uint32_t fullWidth, uint32_t fullHeight);

    bool ReloadShaders(
        rhi::IDevice& device,
        const shader::IShaderCompiler& compiler,
        const std::filesystem::path& shaderDir,
        core::LogBuffer& log);

    void Dispatch(
        rhi::ICommandContext& cmd,
        uint32_t frameIndex,
        const model::PostProcessParams& post,
        rhi::ITexture& sceneHdr);

    rhi::ITexture& GetBloomOutput() { return *m_mips[0]; }

private:
    std::array<std::unique_ptr<rhi::ITexture>, kMipCount> m_mips;
    std::array<std::unique_ptr<rhi::IConstantBuffer>, kMipCount * 2> m_stepCbs;

    std::unique_ptr<rhi::IComputePipeline> m_prefilterPipeline;
    std::unique_ptr<rhi::IComputePipeline> m_downsamplePipeline;
    std::unique_ptr<rhi::IComputePipeline> m_upsamplePipeline;

    uint32_t m_fullWidth = 0;
    uint32_t m_fullHeight = 0;
};

} // namespace caelum::render
