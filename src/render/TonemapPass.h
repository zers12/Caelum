#pragma once

#include "core/LogBuffer.h"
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

class TonemapPass {
public:
    void Initialize(
        rhi::IDevice& device,
        uint32_t width,
        uint32_t height,
        const shader::IShaderCompiler& compiler,
        const std::filesystem::path& shaderDir,
        core::LogBuffer& log);

    void Shutdown();

    void EnsureTargets(rhi::IDevice& device, uint32_t width, uint32_t height);

    bool ReloadShaders(
        rhi::IDevice& device,
        const shader::IShaderCompiler& compiler,
        const std::filesystem::path& shaderDir,
        core::LogBuffer& log);

    void Dispatch(
        rhi::ICommandContext& cmd,
        uint32_t frameIndex,
        const model::PostProcessParams& post,
        rhi::ITexture& sceneHdr,
        rhi::ITexture& bloomTex);

    const rhi::ITexture* GetViewportTexture() const { return m_viewportLdr.get(); }

private:
    std::unique_ptr<rhi::ITexture> m_viewportLdr;
    std::unique_ptr<rhi::IConstantBuffer> m_cb;
    std::unique_ptr<rhi::IComputePipeline> m_pipeline;
    uint32_t m_width = 0;
    uint32_t m_height = 0;
};

} // namespace caelum::render
