#pragma once

#include "core/LogBuffer.h"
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

class NoiseVolumeGeneratorPass {
public:
    static constexpr uint32_t kBaseNoiseDim = 128;
    static constexpr uint32_t kDetailNoiseDim = 32;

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

    void DispatchIfDirty(rhi::ICommandContext& cmd, uint32_t frameIndex, uint32_t seed);
    void MarkDirty() { m_dirty = true; }

    rhi::ITexture& GetBaseNoiseTexture() { return *m_baseNoise; }
    rhi::ITexture& GetDetailNoiseTexture() { return *m_detailNoise; }

private:
    std::unique_ptr<rhi::ITexture> m_baseNoise;
    std::unique_ptr<rhi::ITexture> m_detailNoise;
    std::unique_ptr<rhi::IConstantBuffer> m_baseCb;
    std::unique_ptr<rhi::IConstantBuffer> m_detailCb;

    std::unique_ptr<rhi::IComputePipeline> m_basePipeline;
    std::unique_ptr<rhi::IComputePipeline> m_detailPipeline;
    uint32_t m_lastSeed = UINT32_MAX;
    bool m_dirty = true;
};

} // namespace caelum::render
