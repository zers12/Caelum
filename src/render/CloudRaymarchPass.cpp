#include "render/CloudRaymarchPass.h"
#include <algorithm>
#include <cmath>

namespace caelum::render {

namespace {

struct alignas(16) CloudRaymarchCbData {
    core::Float3 camForward{};
    float padBasis0 = 0.0f;
    core::Float3 camRightScaled{};
    float padBasis1 = 0.0f;
    core::Float3 camUpScaled{};
    float padBasis2 = 0.0f;
    core::Float3 cameraPosMeters{};
    float baseAltitudeMeters = 1500.0f;
    core::Float3 sunDirection{};
    float layerThicknessMeters = 3000.0f;
    float sunIlluminance = 22.0f;
    float worldExtentMeters = 64000.0f;
    float windSkewMeters = 420.0f;
    float anvilBias = 0.18f;
    core::Float2 windDirectionXZ{1.0f, 0.0f};
    float windScrollMeters = 0.0f;
    float extinctionScale = 0.045f;
    float powderStrength = 0.85f;
    float hgForwardG = 0.68f;
    float hgBackwardG = -0.28f;
    float phaseBlend = 0.65f;
    float multiScatterStrength = 0.80f;
    float ambientStrength = 0.52f;
    float detailErosionStrength = 0.36f;
    float baseNoiseScale = 0.00028f;
    float detailNoiseScale = 0.0022f;
    float nearStepMeters = 22.0f;
    float farStepOffsetMeters = 96.0f;
    uint32_t maxSteps = 160;
    uint32_t lightMarchSteps = 6;
    uint32_t enableBayerDither = 0;
    uint32_t enableBlueNoiseJitter = 1;
    uint32_t singleCloudMode = 0;
    uint32_t frameIndex = 0;
    uint32_t raymarchWidth = 0;
    uint32_t raymarchHeight = 0;
    float pad0 = 0.0f;
};

struct alignas(16) CloudCompositeCbData {
    core::Float3 camForward{};
    float cloudBaseAltMeters = 1500.0f;
    core::Float3 camRightScaled{};
    float cloudTopAltMeters = 4500.0f;
    core::Float3 camUpScaled{};
    float padBasis2 = 0.0f;
    core::Mat4 prevViewProj{};
    core::Float3 cameraPosMeters{};
    float temporalAlpha = 0.14f;
    core::Float3 windDisplacement{};
    float padWind = 0.0f;
    uint32_t fullWidth = 0;
    uint32_t fullHeight = 0;
    uint32_t raymarchWidth = 0;
    uint32_t raymarchHeight = 0;
    uint32_t enableTemporal = 1;
    uint32_t historyValid = 0;
    float padEnd0 = 0.0f;
    float padEnd1 = 0.0f;
};

uint32_t ScaledDimension(uint32_t dim, model::RaymarchResolutionScale scale) {
    if (scale == model::RaymarchResolutionScale::Half) {
        return std::max((dim + 1u) / 2u, 1u);
    }
    if (scale == model::RaymarchResolutionScale::Quarter) {
        return std::max((dim + 3u) / 4u, 1u);
    }
    return std::max(dim, 1u);
}

} // namespace

void CloudRaymarchPass::Initialize(
    rhi::IDevice& device,
    uint32_t fullWidth,
    uint32_t fullHeight,
    const shader::IShaderCompiler& compiler,
    const std::filesystem::path& shaderDir,
    core::LogBuffer& log) {
    m_raymarchCb = device.CreateConstantBuffer(sizeof(CloudRaymarchCbData), rhi::kDefaultFramesInFlight);
    m_compositeCb = device.CreateConstantBuffer(sizeof(CloudCompositeCbData), rhi::kDefaultFramesInFlight);

    EnsureTargets(device, fullWidth, fullHeight, model::RaymarchResolutionScale::Full);
    ReloadShaders(device, compiler, shaderDir, log);
}

void CloudRaymarchPass::Shutdown() {
    m_raymarchPipeline.reset();
    m_compositePipeline.reset();
    m_raymarchCb.reset();
    m_compositeCb.reset();
    m_cloudRaw.reset();
    m_cloudDepth.reset();
    for (auto& h : m_history) {
        h.reset();
    }
}

void CloudRaymarchPass::EnsureTargets(
    rhi::IDevice& device,
    uint32_t fullWidth,
    uint32_t fullHeight,
    model::RaymarchResolutionScale scale) {
    fullWidth = std::max(fullWidth, 1u);
    fullHeight = std::max(fullHeight, 1u);
    const bool sizeChanged = (fullWidth != m_fullWidth || fullHeight != m_fullHeight);
    const bool scaleChanged = (scale != m_currentScale);

    if (!sizeChanged && !scaleChanged && m_cloudRaw && m_cloudDepth) {
        return;
    }

    rhi::TextureDesc desc;
    desc.dimension = rhi::TextureDimension::Texture2D;
    desc.format = rhi::TextureFormat::R16G16B16A16Float;
    desc.allowUnorderedAccess = true;
    desc.initialState = rhi::ResourceState::ShaderRead;

    desc.width = ScaledDimension(fullWidth, scale);
    desc.height = ScaledDimension(fullHeight, scale);
    m_cloudRaw = device.CreateTexture(desc);

    rhi::TextureDesc depthDesc = desc;
    depthDesc.format = rhi::TextureFormat::R32Float;
    m_cloudDepth = device.CreateTexture(depthDesc);

    if (sizeChanged || !m_history[0]) {
        desc.width = fullWidth;
        desc.height = fullHeight;
        for (auto& h : m_history) {
            h = device.CreateTexture(desc);
        }
    }

    m_fullWidth = fullWidth;
    m_fullHeight = fullHeight;
    m_currentScale = scale;
    m_historyValid = false;
}

bool CloudRaymarchPass::ReloadShaders(
    rhi::IDevice& device,
    const shader::IShaderCompiler& compiler,
    const std::filesystem::path& shaderDir,
    core::LogBuffer& log) {
    const shader::ShaderTargetFormat fmt = device.GetPreferredShaderFormat();

    const shader::ShaderCompileResult rRm = compiler.CompileFromFile(
        {shaderDir / "CloudRaymarchCS.hlsl", "CSCloudRaymarch", shader::ShaderStage::Compute, fmt, false});
    const shader::ShaderCompileResult rComp = compiler.CompileFromFile(
        {shaderDir / "CloudCompositeCS.hlsl", "CSCloudComposite", shader::ShaderStage::Compute, fmt, false});

    if (!rRm.success || !rComp.success) {
        if (!rRm.success) log.AddError("Shader", "CloudRaymarchCS.hlsl: " + rRm.errorMessage);
        if (!rComp.success) log.AddError("Shader", "CloudCompositeCS.hlsl: " + rComp.errorMessage);
        return false;
    }

    m_raymarchPipeline = device.CreateComputePipeline(rRm.bytecode);
    m_compositePipeline = device.CreateComputePipeline(rComp.bytecode);
    return true;
}

void CloudRaymarchPass::Dispatch(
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
    rhi::ITexture& inOutSceneHdr) {
    if (!m_raymarchPipeline || !m_compositePipeline) {
        return;
    }

    const float windRad = core::DegreesToRadians(state.verticalProfile.windDirectionDeg);
    CloudRaymarchCbData raymarchCb{};
    raymarchCb.camForward = rayBasis.forward;
    raymarchCb.camRightScaled = rayBasis.rightScaled;
    raymarchCb.camUpScaled = rayBasis.upScaled;
    raymarchCb.cameraPosMeters = cameraPosMeters;
    raymarchCb.baseAltitudeMeters = state.verticalProfile.baseAltitudeMeters;
    raymarchCb.sunDirection = core::ComputeSunDirectionFromAngles(state.atmosphere.sunZenithDeg, state.atmosphere.sunAzimuthDeg);
    raymarchCb.layerThicknessMeters = state.verticalProfile.layerThicknessMeters;
    raymarchCb.sunIlluminance = state.atmosphere.sunIlluminance;
    raymarchCb.worldExtentMeters = state.verticalProfile.worldExtentKm * 1000.0f;
    raymarchCb.windSkewMeters = state.verticalProfile.windSkewMeters;
    raymarchCb.anvilBias = state.verticalProfile.anvilBias;
    raymarchCb.windDirectionXZ = core::Float2{std::cos(windRad), std::sin(windRad)};
    raymarchCb.windScrollMeters = windScrollMeters;
    raymarchCb.extinctionScale = state.lighting.extinctionScale;
    raymarchCb.powderStrength = state.lighting.powderStrength;
    raymarchCb.hgForwardG = state.lighting.hgForwardG;
    raymarchCb.hgBackwardG = state.lighting.hgBackwardG;
    raymarchCb.phaseBlend = state.lighting.phaseBlend;
    raymarchCb.multiScatterStrength = state.lighting.multipleScatteringStrength;
    raymarchCb.ambientStrength = state.lighting.ambientStrength;
    raymarchCb.detailErosionStrength = state.lighting.detailErosionStrength;
    raymarchCb.baseNoiseScale = state.lighting.baseNoiseScale;
    raymarchCb.detailNoiseScale = state.lighting.detailNoiseScale;
    raymarchCb.nearStepMeters = state.quality.nearStepMeters;
    raymarchCb.farStepOffsetMeters = state.quality.farStepOffsetMeters;
    raymarchCb.maxSteps = static_cast<uint32_t>(std::max(state.quality.maxSteps, 16));
    raymarchCb.lightMarchSteps = static_cast<uint32_t>(std::max(state.quality.lightMarchSteps, 2));
    raymarchCb.enableBayerDither = state.quality.enableBayerDither ? 1u : 0u;
    raymarchCb.enableBlueNoiseJitter = state.quality.enableBlueNoiseJitter ? 1u : 0u;
    raymarchCb.singleCloudMode = singleCloudMode ? 1u : 0u;
    raymarchCb.frameIndex = monotonicFrameCounter;
    raymarchCb.raymarchWidth = m_cloudRaw->GetWidth();
    raymarchCb.raymarchHeight = m_cloudRaw->GetHeight();
    m_raymarchCb->Update(frameIndex, &raymarchCb, sizeof(raymarchCb));

    cmd.Transition(*m_cloudRaw, rhi::ResourceState::UnorderedAccess);
    cmd.Transition(*m_cloudDepth, rhi::ResourceState::UnorderedAccess);
    {
        rhi::ComputeDispatchDesc d;
        d.pipeline = m_raymarchPipeline.get();
        d.constantBuffer = m_raymarchCb.get();
        d.constantBufferSlot = frameIndex;
        d.srvs[0] = &weatherMap;
        d.srvs[1] = &verticalProfileLut;
        d.srvs[2] = &baseNoiseTexture;
        d.srvs[3] = &detailNoiseTexture;
        d.srvs[4] = &transmittanceLut;
        d.srvs[5] = &skyViewLut;
        d.uavs[0] = m_cloudRaw.get();
        d.uavs[1] = m_cloudDepth.get();
        d.groupCountX = (m_cloudRaw->GetWidth() + 7u) / 8u;
        d.groupCountY = (m_cloudRaw->GetHeight() + 7u) / 8u;
        d.groupCountZ = 1u;
        cmd.DispatchCompute(d);
    }
    cmd.UavBarrier(*m_cloudRaw);
    cmd.UavBarrier(*m_cloudDepth);
    cmd.Transition(*m_cloudRaw, rhi::ResourceState::ShaderRead);
    cmd.Transition(*m_cloudDepth, rhi::ResourceState::ShaderRead);

    // Temporal resolve + Sky/Sun transmittance compositing
    const uint32_t readIdx = m_historyReadIndex;
    const uint32_t writeIdx = 1u - readIdx;
    const float deltaWindScroll = m_historyValid ? (windScrollMeters - m_prevWindScrollMeters) : 0.0f;

    CloudCompositeCbData compositeCb{};
    compositeCb.camForward = rayBasis.forward;
    compositeCb.cloudBaseAltMeters = state.verticalProfile.baseAltitudeMeters;
    compositeCb.camRightScaled = rayBasis.rightScaled;
    compositeCb.cloudTopAltMeters = state.verticalProfile.baseAltitudeMeters + state.verticalProfile.layerThicknessMeters;
    compositeCb.camUpScaled = rayBasis.upScaled;
    compositeCb.prevViewProj = prevViewProj;
    compositeCb.cameraPosMeters = cameraPosMeters;
    compositeCb.temporalAlpha = state.quality.temporalBlendAlpha;
    compositeCb.windDisplacement = core::Float3{
        raymarchCb.windDirectionXZ.x * deltaWindScroll,
        0.12f * deltaWindScroll,
        raymarchCb.windDirectionXZ.y * deltaWindScroll
    };
    compositeCb.fullWidth = m_fullWidth;
    compositeCb.fullHeight = m_fullHeight;
    compositeCb.raymarchWidth = m_cloudRaw->GetWidth();
    compositeCb.raymarchHeight = m_cloudRaw->GetHeight();
    compositeCb.enableTemporal = state.quality.enableTemporalBlend ? 1u : 0u;
    compositeCb.historyValid = m_historyValid ? 1u : 0u;
    m_compositeCb->Update(frameIndex, &compositeCb, sizeof(compositeCb));

    cmd.Transition(*m_history[readIdx], rhi::ResourceState::ShaderRead);
    cmd.Transition(*m_history[writeIdx], rhi::ResourceState::UnorderedAccess);
    cmd.Transition(inOutSceneHdr, rhi::ResourceState::UnorderedAccess);

    {
        rhi::ComputeDispatchDesc d;
        d.pipeline = m_compositePipeline.get();
        d.constantBuffer = m_compositeCb.get();
        d.constantBufferSlot = frameIndex;
        d.srvs[0] = m_cloudRaw.get();
        d.srvs[1] = m_history[readIdx].get();
        d.srvs[2] = m_cloudDepth.get();
        d.uavs[0] = &inOutSceneHdr;
        d.uavs[1] = m_history[writeIdx].get();
        d.groupCountX = (m_fullWidth + 7u) / 8u;
        d.groupCountY = (m_fullHeight + 7u) / 8u;
        d.groupCountZ = 1u;
        cmd.DispatchCompute(d);
    }

    cmd.UavBarrier(inOutSceneHdr);
    cmd.UavBarrier(*m_history[writeIdx]);
    cmd.Transition(inOutSceneHdr, rhi::ResourceState::ShaderRead);

    m_historyReadIndex = writeIdx;
    m_prevWindScrollMeters = windScrollMeters;
    m_historyValid = true;
}

} // namespace caelum::render
