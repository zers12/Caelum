#include "render/BloomPass.h"
#include <algorithm>

namespace caelum::render {

namespace {
struct alignas(16) BloomStepCbData {
    uint32_t targetWidth = 0;
    uint32_t targetHeight = 0;
    float threshold = 1.25f;
    float knee = 0.5f;
};
} // namespace

void BloomPass::Initialize(
    rhi::IDevice& device,
    uint32_t fullWidth,
    uint32_t fullHeight,
    const shader::IShaderCompiler& compiler,
    const std::filesystem::path& shaderDir,
    core::LogBuffer& log) {
    for (auto& cb : m_stepCbs) {
        cb = device.CreateConstantBuffer(sizeof(BloomStepCbData), rhi::kDefaultFramesInFlight);
    }
    EnsureTargets(device, fullWidth, fullHeight);
    ReloadShaders(device, compiler, shaderDir, log);
}

void BloomPass::Shutdown() {
    m_prefilterPipeline.reset();
    m_downsamplePipeline.reset();
    m_upsamplePipeline.reset();
    for (auto& cb : m_stepCbs) {
        cb.reset();
    }
    for (auto& m : m_mips) {
        m.reset();
    }
}

void BloomPass::EnsureTargets(rhi::IDevice& device, uint32_t fullWidth, uint32_t fullHeight) {
    fullWidth = std::max(fullWidth, 1u);
    fullHeight = std::max(fullHeight, 1u);
    if (fullWidth == m_fullWidth && fullHeight == m_fullHeight && m_mips[0]) {
        return;
    }

    rhi::TextureDesc desc;
    desc.dimension = rhi::TextureDimension::Texture2D;
    desc.format = rhi::TextureFormat::R11G11B10Float;
    desc.allowUnorderedAccess = true;
    desc.initialState = rhi::ResourceState::ShaderRead;

    uint32_t w = std::max(fullWidth / 2u, 1u);
    uint32_t h = std::max(fullHeight / 2u, 1u);
    for (uint32_t i = 0; i < kMipCount; ++i) {
        desc.width = w;
        desc.height = h;
        m_mips[i] = device.CreateTexture(desc);
        w = std::max(w / 2u, 1u);
        h = std::max(h / 2u, 1u);
    }

    m_fullWidth = fullWidth;
    m_fullHeight = fullHeight;
}

bool BloomPass::ReloadShaders(
    rhi::IDevice& device,
    const shader::IShaderCompiler& compiler,
    const std::filesystem::path& shaderDir,
    core::LogBuffer& log) {
    const std::filesystem::path file = shaderDir / "BloomCS.hlsl";
    const shader::ShaderTargetFormat fmt = device.GetPreferredShaderFormat();

    const shader::ShaderCompileResult rPre = compiler.CompileFromFile({file, "CSBloomPrefilterDownsample", shader::ShaderStage::Compute, fmt, false});
    const shader::ShaderCompileResult rDown = compiler.CompileFromFile({file, "CSBloomDownsample", shader::ShaderStage::Compute, fmt, false});
    const shader::ShaderCompileResult rUp = compiler.CompileFromFile({file, "CSBloomUpsample", shader::ShaderStage::Compute, fmt, false});

    if (!rPre.success || !rDown.success || !rUp.success) {
        if (!rPre.success) log.AddError("Shader", "CSBloomPrefilterDownsample: " + rPre.errorMessage);
        if (!rDown.success) log.AddError("Shader", "CSBloomDownsample: " + rDown.errorMessage);
        if (!rUp.success) log.AddError("Shader", "CSBloomUpsample: " + rUp.errorMessage);
        return false;
    }

    m_prefilterPipeline = device.CreateComputePipeline(rPre.bytecode);
    m_downsamplePipeline = device.CreateComputePipeline(rDown.bytecode);
    m_upsamplePipeline = device.CreateComputePipeline(rUp.bytecode);
    return true;
}

void BloomPass::Dispatch(
    rhi::ICommandContext& cmd,
    uint32_t frameIndex,
    const model::PostProcessParams& post,
    rhi::ITexture& sceneHdr) {
    if (!m_prefilterPipeline || !m_downsamplePipeline || !m_upsamplePipeline) {
        return;
    }

    cmd.Transition(sceneHdr, rhi::ResourceState::ShaderRead);

    // Mip 0 prefilter + downsample
    {
        BloomStepCbData cb{};
        cb.targetWidth = m_mips[0]->GetWidth();
        cb.targetHeight = m_mips[0]->GetHeight();
        cb.threshold = post.bloomThreshold;
        cb.knee = post.bloomThreshold * 0.5f + 1e-4f;
        m_stepCbs[0]->Update(frameIndex, &cb, sizeof(cb));

        cmd.Transition(*m_mips[0], rhi::ResourceState::UnorderedAccess);
        rhi::ComputeDispatchDesc d;
        d.pipeline = m_prefilterPipeline.get();
        d.constantBuffer = m_stepCbs[0].get();
        d.constantBufferSlot = frameIndex;
        d.srvs[0] = &sceneHdr;
        d.uavs[0] = m_mips[0].get();
        d.groupCountX = (cb.targetWidth + 7u) / 8u;
        d.groupCountY = (cb.targetHeight + 7u) / 8u;
        d.groupCountZ = 1u;
        cmd.DispatchCompute(d);
        cmd.UavBarrier(*m_mips[0]);
        cmd.Transition(*m_mips[0], rhi::ResourceState::ShaderRead);
    }

    // Downsample chain 1..kMipCount-1
    for (uint32_t i = 1; i < kMipCount; ++i) {
        BloomStepCbData cb{};
        cb.targetWidth = m_mips[i]->GetWidth();
        cb.targetHeight = m_mips[i]->GetHeight();
        m_stepCbs[i]->Update(frameIndex, &cb, sizeof(cb));

        cmd.Transition(*m_mips[i], rhi::ResourceState::UnorderedAccess);
        rhi::ComputeDispatchDesc d;
        d.pipeline = m_downsamplePipeline.get();
        d.constantBuffer = m_stepCbs[i].get();
        d.constantBufferSlot = frameIndex;
        d.srvs[0] = m_mips[i - 1].get();
        d.uavs[0] = m_mips[i].get();
        d.groupCountX = (cb.targetWidth + 7u) / 8u;
        d.groupCountY = (cb.targetHeight + 7u) / 8u;
        d.groupCountZ = 1u;
        cmd.DispatchCompute(d);
        cmd.UavBarrier(*m_mips[i]);
        cmd.Transition(*m_mips[i], rhi::ResourceState::ShaderRead);
    }

    // Upsample chain kMipCount-1 -> 0
    for (int i = static_cast<int>(kMipCount) - 2; i >= 0; --i) {
        const uint32_t cbSlot = kMipCount + static_cast<uint32_t>(i);
        BloomStepCbData cb{};
        cb.targetWidth = m_mips[i]->GetWidth();
        cb.targetHeight = m_mips[i]->GetHeight();
        m_stepCbs[cbSlot]->Update(frameIndex, &cb, sizeof(cb));

        cmd.Transition(*m_mips[i + 1], rhi::ResourceState::ShaderRead);
        cmd.Transition(*m_mips[i], rhi::ResourceState::UnorderedAccess);
        rhi::ComputeDispatchDesc d;
        d.pipeline = m_upsamplePipeline.get();
        d.constantBuffer = m_stepCbs[cbSlot].get();
        d.constantBufferSlot = frameIndex;
        d.srvs[0] = m_mips[i + 1].get();
        d.uavs[0] = m_mips[i].get();
        d.groupCountX = (cb.targetWidth + 7u) / 8u;
        d.groupCountY = (cb.targetHeight + 7u) / 8u;
        d.groupCountZ = 1u;
        cmd.DispatchCompute(d);
        cmd.UavBarrier(*m_mips[i]);
        cmd.Transition(*m_mips[i], rhi::ResourceState::ShaderRead);
    }
}

} // namespace caelum::render
