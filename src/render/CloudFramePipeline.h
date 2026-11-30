#pragma once

#include "core/LogBuffer.h"
#include "model/AuthoringActions.h"
#include "model/CloudSandboxSession.h"
#include "render/AtmosphereLutPass.h"
#include "render/BloomPass.h"
#include "render/CloudRaymarchPass.h"
#include "render/NoiseVolumeGeneratorPass.h"
#include "render/TonemapPass.h"
#include "render/VerticalProfileLutPass.h"
#include "render/ViewportCamera.h"
#include "render/WeatherMapPass.h"
#include "rhi/ICommandContext.h"
#include "rhi/IDevice.h"
#include "rhi/IGpuProfiler.h"
#include "rhi/ITexture.h"
#include "shader/IShaderCompiler.h"
#include <cstdint>
#include <filesystem>
#include <memory>

namespace caelum::render {

class CloudFramePipeline {
public:
    void Initialize(
        rhi::IDevice& device,
        uint32_t initialWidth,
        uint32_t initialHeight,
        const shader::IShaderCompiler& compiler,
        const std::filesystem::path& shaderDir,
        core::LogBuffer& log);

    void Shutdown();

    void EnsureViewportTargets(
        rhi::IDevice& device,
        uint32_t desiredWidth,
        uint32_t desiredHeight,
        model::RaymarchResolutionScale scale);

    bool ReloadAllShaders(
        rhi::IDevice& device,
        const shader::IShaderCompiler& compiler,
        const std::filesystem::path& shaderDir,
        core::LogBuffer& log);

    void RecordFrame(
        rhi::ICommandContext& cmd,
        uint32_t backBufferIndex,
        uint32_t monotonicFrame,
        float elapsedSeconds,
        float windScrollMeters,
        model::CloudSandboxSession& sandbox,
        const model::AuthoringActions& frameActions,
        const ViewportCamera& camera,
        rhi::IGpuProfiler& gpuProfiler,
        core::LogBuffer& log);

    void ResetTemporalHistory() { m_cloudRaymarchPass.ResetTemporalHistory(); }

    const rhi::ITexture* GetViewportTexture() const { return m_tonemapPass.GetViewportTexture(); }
    const rhi::ITexture* GetWeatherMapPreviewTexture(bool useWorkingCopy) const {
        return m_weatherPass.GetPreviewTexture(useWorkingCopy);
    }

    rhi::ITexture& GetActiveWeatherMap(bool useWorkingCopy) { return m_weatherPass.GetActiveTexture(useWorkingCopy); }
    rhi::ITexture& GetVerticalProfileLut() { return m_profileLutPass.GetLutTexture(); }

    uint32_t GetViewportWidth() const { return m_viewportWidth; }
    uint32_t GetViewportHeight() const { return m_viewportHeight; }
    uint32_t GetRaymarchWidth() const { return m_cloudRaymarchPass.GetRaymarchWidth(); }
    uint32_t GetRaymarchHeight() const { return m_cloudRaymarchPass.GetRaymarchHeight(); }

private:
    std::unique_ptr<rhi::ITexture> m_sceneHdr;
    NoiseVolumeGeneratorPass m_noisePass;
    WeatherMapPass m_weatherPass;
    VerticalProfileLutPass m_profileLutPass;
    AtmosphereLutPass m_atmospherePass;
    CloudRaymarchPass m_cloudRaymarchPass;
    BloomPass m_bloomPass;
    TonemapPass m_tonemapPass;

    uint32_t m_viewportWidth = 960;
    uint32_t m_viewportHeight = 600;
    bool m_needInitialBaseGen = true;
    bool m_needInitialProfileUpload = true;
};

} // namespace caelum::render
