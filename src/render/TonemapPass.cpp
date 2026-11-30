#include "render/TonemapPass.h"
#include <algorithm>
#include <cmath>

namespace caelum::render {

namespace {
struct alignas(16) TonemapCbData {
    uint32_t outputWidth = 0;
    uint32_t outputHeight = 0;
    float exposureScale = 1.0f;
    float bloomIntensity = 0.2f;
    uint32_t tonemapMethod = 0;
    float pad0[3] = {};
};
} // namespace

void TonemapPass::Initialize(
    rhi::IDevice& device,
    uint32_t width,
    uint32_t height,
    const shader::IShaderCompiler& compiler,
    const std::filesystem::path& shaderDir,
    core::LogBuffer& log) {
    m_cb = device.CreateConstantBuffer(sizeof(TonemapCbData), rhi::kDefaultFramesInFlight);
    EnsureTargets(device, width, height);
    ReloadShaders(device, compiler, shaderDir, log);
}

void TonemapPass::Shutdown() {
    m_pipeline.reset();
    m_cb.reset();
    m_viewportLdr.reset();
}

void TonemapPass::EnsureTargets(rhi::IDevice& device, uint32_t width, uint32_t height) {
    width = std::max(width, 1u);
    height = std::max(height, 1u);
    if (width == m_width && height == m_height && m_viewportLdr) {
        return;
    }

    rhi::TextureDesc desc;
    desc.width = width;
    desc.height = height;
    desc.dimension = rhi::TextureDimension::Texture2D;
    desc.format = rhi::TextureFormat::R8G8B8A8Unorm;
    desc.allowUnorderedAccess = true;
    desc.initialState = rhi::ResourceState::PixelShaderRead;
    m_viewportLdr = device.CreateTexture(desc);

    m_width = width;
    m_height = height;
}

bool TonemapPass::ReloadShaders(
    rhi::IDevice& device,
    const shader::IShaderCompiler& compiler,
    const std::filesystem::path& shaderDir,
    core::LogBuffer& log) {
    const shader::ShaderCompileResult res = compiler.CompileFromFile(
        {shaderDir / "TonemapCS.hlsl", "CSTonemap", shader::ShaderStage::Compute, device.GetPreferredShaderFormat(), false});
    if (!res.success) {
        log.AddError("Shader", "TonemapCS.hlsl: " + res.errorMessage);
        return false;
    }
    m_pipeline = device.CreateComputePipeline(res.bytecode);
    return true;
}

void TonemapPass::Dispatch(
    rhi::ICommandContext& cmd,
    uint32_t frameIndex,
    const model::PostProcessParams& post,
    rhi::ITexture& sceneHdr,
    rhi::ITexture& bloomTex) {
    if (!m_pipeline) {
        return;
    }

    TonemapCbData cb{};
    cb.outputWidth = m_width;
    cb.outputHeight = m_height;
    cb.exposureScale = std::exp2(post.exposureEv);
    cb.bloomIntensity = post.bloomIntensity;
    cb.tonemapMethod = static_cast<uint32_t>(post.tonemapMethod);
    m_cb->Update(frameIndex, &cb, sizeof(cb));

    cmd.Transition(sceneHdr, rhi::ResourceState::ShaderRead);
    cmd.Transition(bloomTex, rhi::ResourceState::ShaderRead);
    cmd.Transition(*m_viewportLdr, rhi::ResourceState::UnorderedAccess);

    {
        rhi::ComputeDispatchDesc d;
        d.pipeline = m_pipeline.get();
        d.constantBuffer = m_cb.get();
        d.constantBufferSlot = frameIndex;
        d.srvs[0] = &sceneHdr;
        d.srvs[1] = &bloomTex;
        d.uavs[0] = m_viewportLdr.get();
        d.groupCountX = (m_width + 7u) / 8u;
        d.groupCountY = (m_height + 7u) / 8u;
        d.groupCountZ = 1u;
        cmd.DispatchCompute(d);
    }

    cmd.UavBarrier(*m_viewportLdr);
    cmd.Transition(*m_viewportLdr, rhi::ResourceState::PixelShaderRead);
}

} // namespace caelum::render
