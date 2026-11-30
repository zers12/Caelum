#include "render/NoiseVolumeGeneratorPass.h"

namespace caelum::render {

namespace {
struct alignas(16) NoiseGenCbData {
    uint32_t resX = 0;
    uint32_t resY = 0;
    uint32_t resZ = 0;
    uint32_t seed = 0;
};
} // namespace

void NoiseVolumeGeneratorPass::Initialize(
    rhi::IDevice& device,
    const shader::IShaderCompiler& compiler,
    const std::filesystem::path& shaderDir,
    core::LogBuffer& log) {
    rhi::TextureDesc baseDesc;
    baseDesc.width = kBaseNoiseDim;
    baseDesc.height = kBaseNoiseDim;
    baseDesc.depth = kBaseNoiseDim;
    baseDesc.dimension = rhi::TextureDimension::Texture3D;
    baseDesc.format = rhi::TextureFormat::R16G16B16A16Float;
    baseDesc.allowUnorderedAccess = true;
    baseDesc.initialState = rhi::ResourceState::ShaderRead;
    m_baseNoise = device.CreateTexture(baseDesc);

    rhi::TextureDesc detailDesc = baseDesc;
    detailDesc.width = kDetailNoiseDim;
    detailDesc.height = kDetailNoiseDim;
    detailDesc.depth = kDetailNoiseDim;
    m_detailNoise = device.CreateTexture(detailDesc);

    m_baseCb = device.CreateConstantBuffer(sizeof(NoiseGenCbData), rhi::kDefaultFramesInFlight);
    m_detailCb = device.CreateConstantBuffer(sizeof(NoiseGenCbData), rhi::kDefaultFramesInFlight);

    ReloadShaders(device, compiler, shaderDir, log);
    m_dirty = true;
}

void NoiseVolumeGeneratorPass::Shutdown() {
    m_basePipeline.reset();
    m_detailPipeline.reset();
    m_baseCb.reset();
    m_detailCb.reset();
    m_baseNoise.reset();
    m_detailNoise.reset();
}

bool NoiseVolumeGeneratorPass::ReloadShaders(
    rhi::IDevice& device,
    const shader::IShaderCompiler& compiler,
    const std::filesystem::path& shaderDir,
    core::LogBuffer& log) {
    const std::filesystem::path path = shaderDir / "NoiseGen3D.hlsl";
    const shader::ShaderTargetFormat fmt = device.GetPreferredShaderFormat();

    const shader::ShaderCompileResult baseRes = compiler.CompileFromFile({path, "CSGenerateBaseNoise", shader::ShaderStage::Compute, fmt, false});
    if (!baseRes.success) {
        log.AddError("Shader", "NoiseGen3D.hlsl (CSGenerateBaseNoise): " + baseRes.errorMessage);
        return false;
    }

    const shader::ShaderCompileResult detailRes = compiler.CompileFromFile({path, "CSGenerateDetailNoise", shader::ShaderStage::Compute, fmt, false});
    if (!detailRes.success) {
        log.AddError("Shader", "NoiseGen3D.hlsl (CSGenerateDetailNoise): " + detailRes.errorMessage);
        return false;
    }

    m_basePipeline = device.CreateComputePipeline(baseRes.bytecode);
    m_detailPipeline = device.CreateComputePipeline(detailRes.bytecode);
    m_dirty = true;
    return true;
}

void NoiseVolumeGeneratorPass::DispatchIfDirty(rhi::ICommandContext& cmd, uint32_t frameIndex, uint32_t seed) {
    if (!m_dirty && m_lastSeed == seed) {
        return;
    }
    if (!m_basePipeline || !m_detailPipeline) {
        return;
    }

    m_lastSeed = seed;
    m_dirty = false;

    NoiseGenCbData baseCb{};
    baseCb.resX = kBaseNoiseDim;
    baseCb.resY = kBaseNoiseDim;
    baseCb.resZ = kBaseNoiseDim;
    baseCb.seed = seed;
    m_baseCb->Update(frameIndex, &baseCb, sizeof(baseCb));

    cmd.Transition(*m_baseNoise, rhi::ResourceState::UnorderedAccess);
    {
        rhi::ComputeDispatchDesc d;
        d.pipeline = m_basePipeline.get();
        d.constantBuffer = m_baseCb.get();
        d.constantBufferSlot = frameIndex;
        d.uavs[0] = m_baseNoise.get();
        d.groupCountX = kBaseNoiseDim / 8u;
        d.groupCountY = kBaseNoiseDim / 8u;
        d.groupCountZ = kBaseNoiseDim / 4u;
        cmd.DispatchCompute(d);
    }
    cmd.UavBarrier(*m_baseNoise);
    cmd.Transition(*m_baseNoise, rhi::ResourceState::ShaderRead);

    NoiseGenCbData detailCb{};
    detailCb.resX = kDetailNoiseDim;
    detailCb.resY = kDetailNoiseDim;
    detailCb.resZ = kDetailNoiseDim;
    detailCb.seed = seed ^ 0x5bd1e995u;
    m_detailCb->Update(frameIndex, &detailCb, sizeof(detailCb));

    cmd.Transition(*m_detailNoise, rhi::ResourceState::UnorderedAccess);
    {
        rhi::ComputeDispatchDesc d;
        d.pipeline = m_detailPipeline.get();
        d.constantBuffer = m_detailCb.get();
        d.constantBufferSlot = frameIndex;
        d.uavs[0] = m_detailNoise.get();
        d.groupCountX = kDetailNoiseDim / 8u;
        d.groupCountY = kDetailNoiseDim / 8u;
        d.groupCountZ = kDetailNoiseDim / 4u;
        cmd.DispatchCompute(d);
    }
    cmd.UavBarrier(*m_detailNoise);
    cmd.Transition(*m_detailNoise, rhi::ResourceState::ShaderRead);
}

} // namespace caelum::render
