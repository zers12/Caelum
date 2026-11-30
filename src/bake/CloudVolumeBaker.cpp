#include "bake/CloudVolumeBaker.h"
#include "bake/CaelumVolumeSerializer.h"
#include "bake/VolumeDdsWriter.h"
#include "core/MathTypes.h"
#include "model/VerticalProfileCurve.h"
#include "rhi/ICommandContext.h"
#include "rhi/IConstantBuffer.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <vector>

namespace caelum::bake {

namespace {

struct alignas(16) BakeCloudVolumeCbData {
    core::Float3 boundsMinMeters{};
    float baseAltitudeMeters = 1500.0f;
    core::Float3 boundsMaxMeters{};
    float layerThicknessMeters = 3000.0f;
    uint32_t resX = 512;
    uint32_t resY = 512;
    uint32_t resZ = 64;
    float worldExtentMeters = 64000.0f;
    core::Float2 windDirectionXZ{1.0f, 0.0f};
    float windSkewMeters = 420.0f;
    float anvilBias = 0.18f;
    uint32_t singleCloudMode = 0;
    float pad0[3] = {};
};

} // namespace

void CloudVolumeBaker::Initialize(
    rhi::IDevice& device,
    const shader::IShaderCompiler& compiler,
    const std::filesystem::path& shaderDir,
    core::LogBuffer& log) {
    ReloadShaders(device, compiler, shaderDir, log);
}

void CloudVolumeBaker::Shutdown() {
    m_bakePipeline.reset();
}

bool CloudVolumeBaker::ReloadShaders(
    rhi::IDevice& device,
    const shader::IShaderCompiler& compiler,
    const std::filesystem::path& shaderDir,
    core::LogBuffer& log) {
    shader::ShaderCompileRequest req;
    req.filePath = shaderDir / "BakeCloudVolumeCS.hlsl";
    req.entryPoint = "CSBakeCloudVolume";
    req.stage = shader::ShaderStage::Compute;
    req.targetFormat = device.GetPreferredShaderFormat();
    req.debugInfo = false;

    const shader::ShaderCompileResult res = compiler.CompileFromFile(req);
    if (!res.success) {
        log.AddError("Shader", "BakeCloudVolumeCS.hlsl: " + res.errorMessage);
        return false;
    }
    m_bakePipeline = device.CreateComputePipeline(res.bytecode);
    return true;
}

bool CloudVolumeBaker::BakeAndExport(
    rhi::IDevice& device,
    const model::CloudDocumentState& state,
    bool singleCloudMode,
    rhi::ITexture& weatherMap,
    rhi::ITexture& verticalProfileLut,
    const std::filesystem::path& outputDir,
    core::LogBuffer& log) {
    if (!m_bakePipeline) {
        log.AddError("Bake", "Cloud volume bake pipeline is not available.");
        return false;
    }

    const auto startTime = std::chrono::high_resolution_clock::now();
    device.WaitIdle();

    const uint32_t resX = static_cast<uint32_t>(std::clamp(state.bakeExport.resolutionX, 32, 1024));
    const uint32_t resY = static_cast<uint32_t>(std::clamp(state.bakeExport.resolutionY, 32, 1024));
    const uint32_t resZ = static_cast<uint32_t>(std::clamp(state.bakeExport.resolutionZ, 8, 256));

    // Compute tight vertical AABB from Vertical Profile so empty air slices are clipped
    float minNormH = 0.0f;
    float maxNormH = 1.0f;
    if (state.bakeExport.clipEmptyBounds) {
        minNormH = 1.0f;
        maxNormH = 0.0f;
        for (int i = 0; i <= 512; ++i) {
            const float h = static_cast<float>(i) / 512.0f;
            const float d = model::VerticalProfileCurve::EvaluateDensity(state.verticalProfile.controlPoints, h);
            if (d > 0.002f) {
                minNormH = std::min(minNormH, h);
                maxNormH = std::max(maxNormH, h);
            }
        }
        if (maxNormH <= minNormH) {
            minNormH = 0.0f;
            maxNormH = 1.0f;
        } else {
            minNormH = core::ClampFloat(minNormH - 0.02f, 0.0f, 1.0f);
            maxNormH = core::ClampFloat(maxNormH + 0.02f, 0.0f, 1.0f);
        }
    }

    const float baseAlt = state.verticalProfile.baseAltitudeMeters;
    const float thickness = state.verticalProfile.layerThicknessMeters;
    const float halfHoriz = singleCloudMode ? 2400.0f : (state.verticalProfile.worldExtentKm * 500.0f);

    const core::Float3 boundsMin{-halfHoriz, baseAlt + minNormH * thickness, -halfHoriz};
    const core::Float3 boundsMax{ halfHoriz, baseAlt + maxNormH * thickness,  halfHoriz};

    rhi::TextureDesc volDesc;
    volDesc.width = resX;
    volDesc.height = resY;
    volDesc.depth = resZ;
    volDesc.dimension = rhi::TextureDimension::Texture3D;
    volDesc.format = rhi::TextureFormat::R8G8B8A8Unorm;
    volDesc.allowUnorderedAccess = true;
    volDesc.initialState = rhi::ResourceState::UnorderedAccess;
    std::unique_ptr<rhi::ITexture> volumeTex = device.CreateTexture(volDesc);

    std::unique_ptr<rhi::IConstantBuffer> bakeCb = device.CreateConstantBuffer(sizeof(BakeCloudVolumeCbData), 1);

    const float windRad = core::DegreesToRadians(state.verticalProfile.windDirectionDeg);
    BakeCloudVolumeCbData cb{};
    cb.boundsMinMeters = boundsMin;
    cb.baseAltitudeMeters = baseAlt;
    cb.boundsMaxMeters = boundsMax;
    cb.layerThicknessMeters = thickness;
    cb.resX = resX;
    cb.resY = resY;
    cb.resZ = resZ;
    cb.worldExtentMeters = state.verticalProfile.worldExtentKm * 1000.0f;
    cb.windDirectionXZ = core::Float2{std::cos(windRad), std::sin(windRad)};
    cb.windSkewMeters = state.verticalProfile.windSkewMeters;
    cb.anvilBias = state.verticalProfile.anvilBias;
    cb.singleCloudMode = singleCloudMode ? 1u : 0u;
    bakeCb->Update(0, &cb, sizeof(cb));

    const rhi::ResourceState prevWeatherState = weatherMap.GetState();
    device.ExecuteImmediate([&](rhi::ICommandContext& cmd) {
        cmd.Transition(weatherMap, rhi::ResourceState::ShaderRead);
        cmd.Transition(verticalProfileLut, rhi::ResourceState::ShaderRead);

        rhi::ComputeDispatchDesc dispatch;
        dispatch.pipeline = m_bakePipeline.get();
        dispatch.constantBuffer = bakeCb.get();
        dispatch.constantBufferSlot = 0;
        dispatch.srvs[0] = &weatherMap;
        dispatch.srvs[1] = &verticalProfileLut;
        dispatch.uavs[0] = volumeTex.get();
        dispatch.groupCountX = (resX + 7u) / 8u;
        dispatch.groupCountY = (resY + 7u) / 8u;
        dispatch.groupCountZ = (resZ + 3u) / 4u;
        cmd.DispatchCompute(dispatch);

        cmd.UavBarrier(*volumeTex);
        cmd.Transition(weatherMap, prevWeatherState);
    });

    std::vector<uint8_t> packedVoxels;
    if (!device.ReadbackTexture3D(*volumeTex, packedVoxels)) {
        log.AddError("Bake", "Failed to read back 3D cloud volume from GPU.");
        return false;
    }

    // Release temporary GPU resources explicitly before file I/O
    bakeCb.reset();
    volumeTex.reset();

    uint32_t nonZeroVoxels = 0;
    const size_t voxelCount = static_cast<size_t>(resX) * resY * resZ;
    for (size_t i = 0; i < voxelCount; ++i) {
        if (packedVoxels[i * 4u] > 0) {
            ++nonZeroVoxels;
        }
    }

    std::error_code ec;
    std::filesystem::create_directories(outputDir, ec);

    CaelumVolumeHeader header{};
    header.width = resX;
    header.height = resY;
    header.depth = resZ;
    header.boundsMinMeters[0] = boundsMin.x;
    header.boundsMinMeters[1] = boundsMin.y;
    header.boundsMinMeters[2] = boundsMin.z;
    header.boundsMaxMeters[0] = boundsMax.x;
    header.boundsMaxMeters[1] = boundsMax.y;
    header.boundsMaxMeters[2] = boundsMax.z;
    header.sliceThicknessMeters = (boundsMax.y - boundsMin.y) / static_cast<float>(resZ);
    header.nonZeroVoxelCount = nonZeroVoxels;

    const std::string stem = state.bakeExport.outputName.empty() ? "cloudscape_authored" : state.bakeExport.outputName;
    const std::filesystem::path volPath = outputDir / (stem + ".cvol");
    const bool okVol = CaelumVolumeSerializer::WriteFile(volPath, header, packedVoxels);

    bool okDds = true;
    if (state.bakeExport.exportDdsSidecar) {
        const std::filesystem::path ddsPath = outputDir / (stem + ".dds");
        okDds = VolumeDdsWriter::WriteVolumeRgba8(ddsPath, resX, resY, resZ, packedVoxels);
    }

    const auto endTime = std::chrono::high_resolution_clock::now();
    const double elapsedMs = std::chrono::duration<double, std::milli>(endTime - startTime).count();
    const double sizeMb = static_cast<double>(sizeof(CaelumVolumeHeader) + packedVoxels.size()) / (1024.0 * 1024.0);
    const double occupancyPct = 100.0 * static_cast<double>(nonZeroVoxels) / static_cast<double>(voxelCount);

    if (okVol && okDds) {
        char msg[512] = {};
        std::snprintf(
            msg,
            sizeof(msg),
            "Exported %ux%ux%u Caelum Volume (%.2f MB, %.1f%% active voxels, AABB Y=[%.0fm..%.0fm], %.1fm/slice) in %.1f ms -> %s",
            resX,
            resY,
            resZ,
            sizeMb,
            occupancyPct,
            boundsMin.y,
            boundsMax.y,
            header.sliceThicknessMeters,
            elapsedMs,
            volPath.string().c_str());
        log.AddInfo("Bake", msg);
        return true;
    }

    log.AddError("Bake", "Failed to write exported Caelum Volume / DDS files to " + outputDir.string());
    return false;
}

} // namespace caelum::bake
