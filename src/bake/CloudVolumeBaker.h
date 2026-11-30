#pragma once

#include "core/LogBuffer.h"
#include "model/CloudAuthoringParams.h"
#include "rhi/IComputePipeline.h"
#include "rhi/IDevice.h"
#include "rhi/ITexture.h"
#include "shader/IShaderCompiler.h"
#include <filesystem>
#include <memory>

namespace caelum::bake {

class CloudVolumeBaker {
public:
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

    bool BakeAndExport(
        rhi::IDevice& device,
        const model::CloudDocumentState& state,
        bool singleCloudMode,
        rhi::ITexture& weatherMap,
        rhi::ITexture& verticalProfileLut,
        const std::filesystem::path& outputDir,
        core::LogBuffer& log);

private:
    std::unique_ptr<rhi::IComputePipeline> m_bakePipeline;
};

} // namespace caelum::bake
