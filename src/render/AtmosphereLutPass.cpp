#include "render/AtmosphereLutPass.h"
#include <cmath>

namespace caelum::render {

namespace {

struct alignas(16) AtmosphereLutCbData {
    core::Float3 sunDirection{};
    float sunIlluminance = 20.0f;
    core::Float3 cameraPosMeters{};
    float mieTurbidity = 1.2f;
    float groundAlbedo = 0.18f;
    uint32_t lutWidth = 0;
    uint32_t lutHeight = 0;
    float pad0 = 0.0f;
};

struct alignas(16) SkyBackgroundCbData {
    core::Float3 camForward{};
    float sunDiskCosAngle = 0.9999f;
    core::Float3 camRightScaled{};
    float sunIlluminance = 20.0f;
    core::Float3 camUpScaled{};
    float pad0 = 0.0f;
    core::Float3 cameraPosMeters{};
    float pad1 = 0.0f;
    core::Float3 sunDirection{};
    float pad2 = 0.0f;
    uint32_t outputWidth = 0;
    uint32_t outputHeight = 0;
    core::Float2 pad3{};
};

} // namespace

void AtmosphereLutPass::Initialize(
    rhi::IDevice& device,
    const shader::IShaderCompiler& compiler,
    const std::filesystem::path& shaderDir,
    core::LogBuffer& log) {
    rhi::TextureDesc desc;
    desc.dimension = rhi::TextureDimension::Texture2D;
    desc.format = rhi::TextureFormat::R16G16B16A16Float;
    desc.allowUnorderedAccess = true;
    desc.initialState = rhi::ResourceState::ShaderRead;

    desc.width = kTransmittanceWidth;
    desc.height = kTransmittanceHeight;
    m_transmittanceLut = device.CreateTexture(desc);

    desc.width = kMultiScatterDim;
    desc.height = kMultiScatterDim;
    m_multiScatterLut = device.CreateTexture(desc);

    desc.width = kSkyViewWidth;
    desc.height = kSkyViewHeight;
    m_skyViewLut = device.CreateTexture(desc);

    m_transmittanceCb = device.CreateConstantBuffer(sizeof(AtmosphereLutCbData), rhi::kDefaultFramesInFlight);
    m_multiScatterCb = device.CreateConstantBuffer(sizeof(AtmosphereLutCbData), rhi::kDefaultFramesInFlight);
    m_skyViewCb = device.CreateConstantBuffer(sizeof(AtmosphereLutCbData), rhi::kDefaultFramesInFlight);
    m_skyBackgroundCb = device.CreateConstantBuffer(sizeof(SkyBackgroundCbData), rhi::kDefaultFramesInFlight);

    ReloadShaders(device, compiler, shaderDir, log);
}

void AtmosphereLutPass::Shutdown() {
    m_transmittancePipeline.reset();
    m_multiScatterPipeline.reset();
    m_skyViewPipeline.reset();
    m_skyBackgroundPipeline.reset();
    m_transmittanceCb.reset();
    m_multiScatterCb.reset();
    m_skyViewCb.reset();
    m_skyBackgroundCb.reset();
    m_transmittanceLut.reset();
    m_multiScatterLut.reset();
    m_skyViewLut.reset();
}

bool AtmosphereLutPass::ReloadShaders(
    rhi::IDevice& device,
    const shader::IShaderCompiler& compiler,
    const std::filesystem::path& shaderDir,
    core::LogBuffer& log) {
    const std::filesystem::path lutFile = shaderDir / "AtmosphereLutsCS.hlsl";
    const std::filesystem::path bgFile = shaderDir / "SkyBackgroundCS.hlsl";
    const shader::ShaderTargetFormat fmt = device.GetPreferredShaderFormat();

    const shader::ShaderCompileResult rTrans = compiler.CompileFromFile({lutFile, "CSTransmittanceLut", shader::ShaderStage::Compute, fmt, false});
    const shader::ShaderCompileResult rMs = compiler.CompileFromFile({lutFile, "CSMultiScatteringLut", shader::ShaderStage::Compute, fmt, false});
    const shader::ShaderCompileResult rSv = compiler.CompileFromFile({lutFile, "CSSkyViewLut", shader::ShaderStage::Compute, fmt, false});
    const shader::ShaderCompileResult rBg = compiler.CompileFromFile({bgFile, "CSSkyBackground", shader::ShaderStage::Compute, fmt, false});

    if (!rTrans.success || !rMs.success || !rSv.success || !rBg.success) {
        if (!rTrans.success) log.AddError("Shader", "CSTransmittanceLut: " + rTrans.errorMessage);
        if (!rMs.success) log.AddError("Shader", "CSMultiScatteringLut: " + rMs.errorMessage);
        if (!rSv.success) log.AddError("Shader", "CSSkyViewLut: " + rSv.errorMessage);
        if (!rBg.success) log.AddError("Shader", "CSSkyBackground: " + rBg.errorMessage);
        return false;
    }

    m_transmittancePipeline = device.CreateComputePipeline(rTrans.bytecode);
    m_multiScatterPipeline = device.CreateComputePipeline(rMs.bytecode);
    m_skyViewPipeline = device.CreateComputePipeline(rSv.bytecode);
    m_skyBackgroundPipeline = device.CreateComputePipeline(rBg.bytecode);
    return true;
}

void AtmosphereLutPass::DispatchLutsAndSkyBackground(
    rhi::ICommandContext& cmd,
    uint32_t frameIndex,
    const model::AtmosphereSunParams& atmosphere,
    const core::Float3& cameraPosMeters,
    const core::CameraRayBasis& rayBasis,
    rhi::ITexture& outSceneHdr) {
    if (!m_transmittancePipeline || !m_multiScatterPipeline || !m_skyViewPipeline || !m_skyBackgroundPipeline) {
        return;
    }

    const core::Float3 sunDir = core::ComputeSunDirectionFromAngles(atmosphere.sunZenithDeg, atmosphere.sunAzimuthDeg);

    AtmosphereLutCbData baseCb{};
    baseCb.sunDirection = sunDir;
    baseCb.sunIlluminance = atmosphere.sunIlluminance;
    baseCb.cameraPosMeters = cameraPosMeters;
    baseCb.mieTurbidity = atmosphere.mieTurbidity;
    baseCb.groundAlbedo = atmosphere.groundAlbedo;

    // 1. Transmittance LUT (256x64)
    baseCb.lutWidth = kTransmittanceWidth;
    baseCb.lutHeight = kTransmittanceHeight;
    m_transmittanceCb->Update(frameIndex, &baseCb, sizeof(baseCb));

    cmd.Transition(*m_transmittanceLut, rhi::ResourceState::UnorderedAccess);
    {
        rhi::ComputeDispatchDesc d;
        d.pipeline = m_transmittancePipeline.get();
        d.constantBuffer = m_transmittanceCb.get();
        d.constantBufferSlot = frameIndex;
        d.uavs[0] = m_transmittanceLut.get();
        d.groupCountX = kTransmittanceWidth / 8u;
        d.groupCountY = kTransmittanceHeight / 8u;
        d.groupCountZ = 1u;
        cmd.DispatchCompute(d);
    }
    cmd.UavBarrier(*m_transmittanceLut);
    cmd.Transition(*m_transmittanceLut, rhi::ResourceState::ShaderRead);

    // 2. Multi-Scattering LUT (32x32)
    baseCb.lutWidth = kMultiScatterDim;
    baseCb.lutHeight = kMultiScatterDim;
    m_multiScatterCb->Update(frameIndex, &baseCb, sizeof(baseCb));

    cmd.Transition(*m_multiScatterLut, rhi::ResourceState::UnorderedAccess);
    {
        rhi::ComputeDispatchDesc d;
        d.pipeline = m_multiScatterPipeline.get();
        d.constantBuffer = m_multiScatterCb.get();
        d.constantBufferSlot = frameIndex;
        d.srvs[0] = m_transmittanceLut.get();
        d.uavs[0] = m_multiScatterLut.get();
        d.groupCountX = kMultiScatterDim / 8u;
        d.groupCountY = kMultiScatterDim / 8u;
        d.groupCountZ = 1u;
        cmd.DispatchCompute(d);
    }
    cmd.UavBarrier(*m_multiScatterLut);
    cmd.Transition(*m_multiScatterLut, rhi::ResourceState::ShaderRead);

    // 3. Sky-View LUT (192x108)
    baseCb.lutWidth = kSkyViewWidth;
    baseCb.lutHeight = kSkyViewHeight;
    m_skyViewCb->Update(frameIndex, &baseCb, sizeof(baseCb));

    cmd.Transition(*m_skyViewLut, rhi::ResourceState::UnorderedAccess);
    {
        rhi::ComputeDispatchDesc d;
        d.pipeline = m_skyViewPipeline.get();
        d.constantBuffer = m_skyViewCb.get();
        d.constantBufferSlot = frameIndex;
        d.srvs[0] = m_transmittanceLut.get();
        d.srvs[1] = m_multiScatterLut.get();
        d.uavs[0] = m_skyViewLut.get();
        d.groupCountX = (kSkyViewWidth + 7u) / 8u;
        d.groupCountY = (kSkyViewHeight + 7u) / 8u;
        d.groupCountZ = 1u;
        cmd.DispatchCompute(d);
    }
    cmd.UavBarrier(*m_skyViewLut);
    cmd.Transition(*m_skyViewLut, rhi::ResourceState::ShaderRead);

    // 4. Sky Background + Sun Disk into HDR scene buffer
    SkyBackgroundCbData bgCb{};
    bgCb.camForward = rayBasis.forward;
    bgCb.sunDiskCosAngle = std::cos(core::DegreesToRadians(atmosphere.sunDiskAngularRadiusDeg));
    bgCb.camRightScaled = rayBasis.rightScaled;
    bgCb.sunIlluminance = atmosphere.sunIlluminance;
    bgCb.camUpScaled = rayBasis.upScaled;
    bgCb.cameraPosMeters = cameraPosMeters;
    bgCb.sunDirection = sunDir;
    bgCb.outputWidth = outSceneHdr.GetWidth();
    bgCb.outputHeight = outSceneHdr.GetHeight();
    m_skyBackgroundCb->Update(frameIndex, &bgCb, sizeof(bgCb));

    cmd.Transition(outSceneHdr, rhi::ResourceState::UnorderedAccess);
    {
        rhi::ComputeDispatchDesc d;
        d.pipeline = m_skyBackgroundPipeline.get();
        d.constantBuffer = m_skyBackgroundCb.get();
        d.constantBufferSlot = frameIndex;
        d.srvs[0] = m_transmittanceLut.get();
        d.srvs[1] = m_skyViewLut.get();
        d.uavs[0] = &outSceneHdr;
        d.groupCountX = (outSceneHdr.GetWidth() + 7u) / 8u;
        d.groupCountY = (outSceneHdr.GetHeight() + 7u) / 8u;
        d.groupCountZ = 1u;
        cmd.DispatchCompute(d);
    }
    cmd.UavBarrier(outSceneHdr);
}

} // namespace caelum::render
