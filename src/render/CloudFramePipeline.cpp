#include "render/CloudFramePipeline.h"
#include <algorithm>

namespace caelum::render {

namespace {

uint32_t ComputeScaledDimension(uint32_t dim, model::RaymarchResolutionScale scale) {
    if (scale == model::RaymarchResolutionScale::Half) {
        return std::max((dim + 1u) / 2u, 1u);
    }
    if (scale == model::RaymarchResolutionScale::Quarter) {
        return std::max((dim + 3u) / 4u, 1u);
    }
    return std::max(dim, 1u);
}

} // namespace

void CloudFramePipeline::Initialize(
    rhi::IDevice& device,
    uint32_t initialWidth,
    uint32_t initialHeight,
    const shader::IShaderCompiler& compiler,
    const std::filesystem::path& shaderDir,
    core::LogBuffer& log) {
    m_viewportWidth = std::clamp(initialWidth, 64u, 3840u);
    m_viewportHeight = std::clamp(initialHeight, 64u, 2160u);

    rhi::TextureDesc hdrDesc;
    hdrDesc.width = m_viewportWidth;
    hdrDesc.height = m_viewportHeight;
    hdrDesc.dimension = rhi::TextureDimension::Texture2D;
    hdrDesc.format = rhi::TextureFormat::R16G16B16A16Float;
    hdrDesc.allowUnorderedAccess = true;
    hdrDesc.initialState = rhi::ResourceState::ShaderRead;
    m_sceneHdr = device.CreateTexture(hdrDesc);

    m_noisePass.Initialize(device, compiler, shaderDir, log);
    m_weatherPass.Initialize(device, compiler, shaderDir, log);
    m_profileLutPass.Initialize(device);
    m_atmospherePass.Initialize(device, compiler, shaderDir, log);
    m_cloudRaymarchPass.Initialize(device, m_viewportWidth, m_viewportHeight, compiler, shaderDir, log);
    m_bloomPass.Initialize(device, m_viewportWidth, m_viewportHeight, compiler, shaderDir, log);
    m_tonemapPass.Initialize(device, m_viewportWidth, m_viewportHeight, compiler, shaderDir, log);

    m_needInitialBaseGen = true;
    m_needInitialProfileUpload = true;
}

void CloudFramePipeline::Shutdown() {
    m_tonemapPass.Shutdown();
    m_bloomPass.Shutdown();
    m_cloudRaymarchPass.Shutdown();
    m_atmospherePass.Shutdown();
    m_profileLutPass.Shutdown();
    m_weatherPass.Shutdown();
    m_noisePass.Shutdown();
    m_sceneHdr.reset();
}

void CloudFramePipeline::EnsureViewportTargets(
    rhi::IDevice& device,
    uint32_t desiredWidth,
    uint32_t desiredHeight,
    model::RaymarchResolutionScale scale) {
    desiredWidth = std::clamp(desiredWidth, 64u, 3840u);
    desiredHeight = std::clamp(desiredHeight, 64u, 2160u);

    const bool sizeChanged = (desiredWidth != m_viewportWidth || desiredHeight != m_viewportHeight);
    const uint32_t prevRmW = m_cloudRaymarchPass.GetRaymarchWidth();
    const uint32_t prevRmH = m_cloudRaymarchPass.GetRaymarchHeight();

    if (sizeChanged) {
        device.WaitIdle();
        m_viewportWidth = desiredWidth;
        m_viewportHeight = desiredHeight;

        rhi::TextureDesc hdrDesc;
        hdrDesc.width = m_viewportWidth;
        hdrDesc.height = m_viewportHeight;
        hdrDesc.dimension = rhi::TextureDimension::Texture2D;
        hdrDesc.format = rhi::TextureFormat::R16G16B16A16Float;
        hdrDesc.allowUnorderedAccess = true;
        hdrDesc.initialState = rhi::ResourceState::ShaderRead;
        m_sceneHdr = device.CreateTexture(hdrDesc);

        m_cloudRaymarchPass.EnsureTargets(device, m_viewportWidth, m_viewportHeight, scale);
        m_bloomPass.EnsureTargets(device, m_viewportWidth, m_viewportHeight);
        m_tonemapPass.EnsureTargets(device, m_viewportWidth, m_viewportHeight);
    } else {
        const uint32_t targetRmW = ComputeScaledDimension(m_viewportWidth, scale);
        const uint32_t targetRmH = ComputeScaledDimension(m_viewportHeight, scale);
        if (targetRmW != prevRmW || targetRmH != prevRmH || prevRmH == 0) {
            device.WaitIdle();
            m_cloudRaymarchPass.EnsureTargets(device, m_viewportWidth, m_viewportHeight, scale);
        }
    }
}

bool CloudFramePipeline::ReloadAllShaders(
    rhi::IDevice& device,
    const shader::IShaderCompiler& compiler,
    const std::filesystem::path& shaderDir,
    core::LogBuffer& log) {
    bool allOk = true;
    allOk &= m_noisePass.ReloadShaders(device, compiler, shaderDir, log);
    allOk &= m_weatherPass.ReloadShaders(device, compiler, shaderDir, log);
    allOk &= m_atmospherePass.ReloadShaders(device, compiler, shaderDir, log);
    allOk &= m_cloudRaymarchPass.ReloadShaders(device, compiler, shaderDir, log);
    allOk &= m_bloomPass.ReloadShaders(device, compiler, shaderDir, log);
    allOk &= m_tonemapPass.ReloadShaders(device, compiler, shaderDir, log);

    m_cloudRaymarchPass.ResetTemporalHistory();
    return allOk;
}

void CloudFramePipeline::RecordFrame(
    rhi::ICommandContext& cmd,
    uint32_t backBufferIndex,
    uint32_t monotonicFrame,
    float elapsedSeconds,
    float windScrollMeters,
    model::CloudSandboxSession& sandbox,
    const model::AuthoringActions& frameActions,
    const ViewportCamera& camera,
    rhi::IGpuProfiler& gpuProfiler,
    core::LogBuffer& log) {
    const model::CloudDocumentState& activeState = sandbox.ActiveState();
    const bool useWorkingWeather = sandbox.IsSingleCloudMode();

    // 1. Authoring Data Updates (3D Noise, Sandbox Copies, Weather Map Gen/Brush, 1D Vertical Profile LUT)
    {
        rhi::ScopedGpuPass pass(gpuProfiler, cmd, "Authoring Data & LUTs");
        m_noisePass.DispatchIfDirty(cmd, backBufferIndex, activeState.generative.seed);

        if (m_needInitialBaseGen) {
            m_weatherPass.DispatchGenerateBase(cmd, backBufferIndex, false, activeState.generative);
            m_weatherPass.CopySceneToWorking(cmd);
            m_needInitialBaseGen = false;
        }
        if (sandbox.ConsumeSnapshotGpuWeatherRequest()) {
            m_weatherPass.CopySceneToWorking(cmd);
            m_cloudRaymarchPass.ResetTemporalHistory();
        }
        if (sandbox.ConsumeCommitGpuWeatherRequest()) {
            m_weatherPass.CopyWorkingToScene(cmd);
            m_cloudRaymarchPass.ResetTemporalHistory();
            log.AddInfo("Sandbox", "Applied Single Cloud working copy to main scene.");
        }
        if (sandbox.ConsumeDiscardGpuWeatherRequest()) {
            m_cloudRaymarchPass.ResetTemporalHistory();
            log.AddInfo("Sandbox", "Discarded Single Cloud working copy.");
        }

        if (frameActions.requestGenerateBaseMap) {
            m_weatherPass.DispatchGenerateBase(cmd, backBufferIndex, useWorkingWeather, activeState.generative);
            m_cloudRaymarchPass.ResetTemporalHistory();
        }
        if (frameActions.hasWeatherBrushStroke) {
            m_weatherPass.DispatchBrushStroke(
                cmd,
                backBufferIndex,
                useWorkingWeather,
                activeState.brush,
                frameActions.weatherBrushUv,
                elapsedSeconds * 1.37f);
            m_cloudRaymarchPass.ResetTemporalHistory();
        }
        if (m_needInitialProfileUpload || frameActions.verticalProfileChanged) {
            m_profileLutPass.UpdateLut(cmd, backBufferIndex, activeState.verticalProfile);
            m_needInitialProfileUpload = false;
            m_cloudRaymarchPass.ResetTemporalHistory();
        }
        if (frameActions.atmosphereChanged || frameActions.cloudParamsChanged) {
            m_cloudRaymarchPass.ResetTemporalHistory();
        }
    }

    // 2. Atmosphere LUTs + Sky & Sun Disk Pass
    {
        rhi::ScopedGpuPass pass(gpuProfiler, cmd, "Atmosphere & Sun Disk");
        m_atmospherePass.DispatchLutsAndSkyBackground(
            cmd,
            backBufferIndex,
            activeState.atmosphere,
            camera.GetPositionMeters(),
            camera.GetRayBasis(),
            *m_sceneHdr);
    }

    // 3. Volumetric Cloud Raymarching & Temporal Sky Composite
    {
        rhi::ScopedGpuPass pass(gpuProfiler, cmd, "Volumetric Cloud Raymarch");
        m_cloudRaymarchPass.Dispatch(
            cmd,
            backBufferIndex,
            monotonicFrame,
            windScrollMeters,
            useWorkingWeather,
            activeState,
            camera.GetPositionMeters(),
            camera.GetRayBasis(),
            camera.GetPrevViewProj(),
            m_weatherPass.GetActiveTexture(useWorkingWeather),
            m_profileLutPass.GetLutTexture(),
            m_noisePass.GetBaseNoiseTexture(),
            m_noisePass.GetDetailNoiseTexture(),
            m_atmospherePass.GetTransmittanceLut(),
            m_atmospherePass.GetSkyViewLut(),
            *m_sceneHdr);
    }

    // 4. HDR Bloom + Exposure & Tonemapping
    {
        rhi::ScopedGpuPass pass(gpuProfiler, cmd, "Bloom & Tonemap");
        m_bloomPass.Dispatch(cmd, backBufferIndex, activeState.postProcess, *m_sceneHdr);
        m_tonemapPass.Dispatch(
            cmd, backBufferIndex, activeState.postProcess, *m_sceneHdr, m_bloomPass.GetBloomOutput());
    }
}

} // namespace caelum::render
