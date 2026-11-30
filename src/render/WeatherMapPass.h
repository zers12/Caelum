#pragma once

#include "core/LogBuffer.h"
#include "core/MathTypes.h"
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

class WeatherMapPass {
public:
    static constexpr uint32_t kWeatherMapSize = 512;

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

    void CopySceneToWorking(rhi::ICommandContext& cmd);
    void CopyWorkingToScene(rhi::ICommandContext& cmd);

    void DispatchGenerateBase(
        rhi::ICommandContext& cmd,
        uint32_t frameIndex,
        bool useWorkingCopy,
        const model::GenerativeParams& params);

    void DispatchBrushStroke(
        rhi::ICommandContext& cmd,
        uint32_t frameIndex,
        bool useWorkingCopy,
        const model::WeatherBrushParams& brush,
        const core::Float2& strokeUv,
        float strokeSeed);

    rhi::ITexture& GetActiveTexture(bool useWorkingCopy) {
        return useWorkingCopy ? *m_workingWeatherMap : *m_sceneWeatherMap;
    }

    const rhi::ITexture* GetPreviewTexture(bool useWorkingCopy) const {
        return useWorkingCopy ? m_workingWeatherMap.get() : m_sceneWeatherMap.get();
    }

private:
    void CopyTexture(rhi::ICommandContext& cmd, rhi::ITexture& src, rhi::ITexture& dst);

    std::unique_ptr<rhi::ITexture> m_sceneWeatherMap;
    std::unique_ptr<rhi::ITexture> m_workingWeatherMap;

    std::unique_ptr<rhi::IConstantBuffer> m_generateCb;
    std::unique_ptr<rhi::IConstantBuffer> m_brushCb;

    std::unique_ptr<rhi::IComputePipeline> m_generatePipeline;
    std::unique_ptr<rhi::IComputePipeline> m_brushPipeline;
};

} // namespace caelum::render
