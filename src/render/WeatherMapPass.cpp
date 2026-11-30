#include "render/WeatherMapPass.h"

namespace caelum::render {

namespace {

struct alignas(16) WeatherGenCbData {
    uint32_t mapWidth = 0;
    uint32_t mapHeight = 0;
    uint32_t seed = 0;
    uint32_t baseCloudType = 0;
    float coverage = 0.5f;
    float baseFrequency = 3.5f;
    float typeVariation = 0.3f;
    float densityScaleBase = 0.82f;
};

struct alignas(16) WeatherBrushCbData {
    uint32_t mapWidth = 0;
    uint32_t mapHeight = 0;
    core::Float2 strokeCenterUv{};
    float brushRadiusUv = 0.08f;
    float brushFalloff = 0.65f;
    float brushStrength = 0.45f;
    float targetValue = 0.85f;
    float jitterStrength = 0.35f;
    float jitterFrequency = 14.0f;
    float strokeSeed = 0.0f;
    float pad0 = 0.0f;
    core::Float4 channelWriteMask{};
};

} // namespace

void WeatherMapPass::Initialize(
    rhi::IDevice& device,
    const shader::IShaderCompiler& compiler,
    const std::filesystem::path& shaderDir,
    core::LogBuffer& log) {
    rhi::TextureDesc desc;
    desc.width = kWeatherMapSize;
    desc.height = kWeatherMapSize;
    desc.dimension = rhi::TextureDimension::Texture2D;
    desc.format = rhi::TextureFormat::R16G16B16A16Float;
    desc.allowUnorderedAccess = true;
    desc.createChannelSwizzleViews = true;
    desc.initialState = rhi::ResourceState::AllShaderRead;

    m_sceneWeatherMap = device.CreateTexture(desc);
    m_workingWeatherMap = device.CreateTexture(desc);

    m_generateCb = device.CreateConstantBuffer(sizeof(WeatherGenCbData), rhi::kDefaultFramesInFlight);
    m_brushCb = device.CreateConstantBuffer(sizeof(WeatherBrushCbData), rhi::kDefaultFramesInFlight);

    ReloadShaders(device, compiler, shaderDir, log);
}

void WeatherMapPass::Shutdown() {
    m_generatePipeline.reset();
    m_brushPipeline.reset();
    m_generateCb.reset();
    m_brushCb.reset();
    m_sceneWeatherMap.reset();
    m_workingWeatherMap.reset();
}

bool WeatherMapPass::ReloadShaders(
    rhi::IDevice& device,
    const shader::IShaderCompiler& compiler,
    const std::filesystem::path& shaderDir,
    core::LogBuffer& log) {
    const shader::ShaderTargetFormat fmt = device.GetPreferredShaderFormat();

    const shader::ShaderCompileResult genRes = compiler.CompileFromFile(
        {shaderDir / "WeatherGenerateCS.hlsl", "CSGenerateWeather", shader::ShaderStage::Compute, fmt, false});
    if (!genRes.success) {
        log.AddError("Shader", "WeatherGenerateCS.hlsl: " + genRes.errorMessage);
        return false;
    }

    const shader::ShaderCompileResult brushRes = compiler.CompileFromFile(
        {shaderDir / "WeatherBrushCS.hlsl", "CSBrushWeather", shader::ShaderStage::Compute, fmt, false});
    if (!brushRes.success) {
        log.AddError("Shader", "WeatherBrushCS.hlsl: " + brushRes.errorMessage);
        return false;
    }

    m_generatePipeline = device.CreateComputePipeline(genRes.bytecode);
    m_brushPipeline = device.CreateComputePipeline(brushRes.bytecode);
    return true;
}

void WeatherMapPass::CopySceneToWorking(rhi::ICommandContext& cmd) {
    CopyTexture(cmd, *m_sceneWeatherMap, *m_workingWeatherMap);
}

void WeatherMapPass::CopyWorkingToScene(rhi::ICommandContext& cmd) {
    CopyTexture(cmd, *m_workingWeatherMap, *m_sceneWeatherMap);
}

void WeatherMapPass::CopyTexture(rhi::ICommandContext& cmd, rhi::ITexture& src, rhi::ITexture& dst) {
    cmd.Transition(src, rhi::ResourceState::CopySource);
    cmd.Transition(dst, rhi::ResourceState::CopyDest);
    cmd.CopyTexture(src, dst);
    cmd.Transition(src, rhi::ResourceState::AllShaderRead);
    cmd.Transition(dst, rhi::ResourceState::AllShaderRead);
}

void WeatherMapPass::DispatchGenerateBase(
    rhi::ICommandContext& cmd,
    uint32_t frameIndex,
    bool useWorkingCopy,
    const model::GenerativeParams& params) {
    if (!m_generatePipeline) {
        return;
    }
    rhi::ITexture& target = GetActiveTexture(useWorkingCopy);

    WeatherGenCbData cb{};
    cb.mapWidth = kWeatherMapSize;
    cb.mapHeight = kWeatherMapSize;
    cb.seed = params.seed;
    cb.baseCloudType = static_cast<uint32_t>(params.baseCloudType);
    cb.coverage = params.coverage;
    cb.baseFrequency = params.baseFrequency;
    cb.typeVariation = params.typeVariation;
    cb.densityScaleBase = params.densityScaleBase;
    m_generateCb->Update(frameIndex, &cb, sizeof(cb));

    cmd.Transition(target, rhi::ResourceState::UnorderedAccess);
    {
        rhi::ComputeDispatchDesc d;
        d.pipeline = m_generatePipeline.get();
        d.constantBuffer = m_generateCb.get();
        d.constantBufferSlot = frameIndex;
        d.uavs[0] = &target;
        d.groupCountX = kWeatherMapSize / 8u;
        d.groupCountY = kWeatherMapSize / 8u;
        d.groupCountZ = 1u;
        cmd.DispatchCompute(d);
    }
    cmd.UavBarrier(target);
    cmd.Transition(target, rhi::ResourceState::AllShaderRead);
}

void WeatherMapPass::DispatchBrushStroke(
    rhi::ICommandContext& cmd,
    uint32_t frameIndex,
    bool useWorkingCopy,
    const model::WeatherBrushParams& brush,
    const core::Float2& strokeUv,
    float strokeSeed) {
    if (!m_brushPipeline || brush.activeChannel == model::WeatherChannel::CompositeRgb) {
        return;
    }
    rhi::ITexture& target = GetActiveTexture(useWorkingCopy);

    WeatherBrushCbData cb{};
    cb.mapWidth = kWeatherMapSize;
    cb.mapHeight = kWeatherMapSize;
    cb.strokeCenterUv = strokeUv;
    cb.brushRadiusUv = brush.brushRadius;
    cb.brushFalloff = brush.brushFalloff;
    cb.brushStrength = brush.brushStrength;
    cb.targetValue = brush.eraseMode ? 0.0f : brush.targetValue;
    cb.jitterStrength = brush.jitterStrength;
    cb.jitterFrequency = brush.jitterFrequency;
    cb.strokeSeed = strokeSeed;

    if (brush.activeChannel == model::WeatherChannel::Coverage) {
        cb.channelWriteMask = core::Float4{1.0f, 0.0f, 0.0f, 0.0f};
    } else if (brush.activeChannel == model::WeatherChannel::Type) {
        cb.channelWriteMask = core::Float4{0.0f, 1.0f, 0.0f, 0.0f};
    } else if (brush.activeChannel == model::WeatherChannel::DensityScale) {
        cb.channelWriteMask = core::Float4{0.0f, 0.0f, 1.0f, 0.0f};
    }
    m_brushCb->Update(frameIndex, &cb, sizeof(cb));

    cmd.Transition(target, rhi::ResourceState::UnorderedAccess);
    {
        rhi::ComputeDispatchDesc d;
        d.pipeline = m_brushPipeline.get();
        d.constantBuffer = m_brushCb.get();
        d.constantBufferSlot = frameIndex;
        d.uavs[0] = &target;
        d.groupCountX = kWeatherMapSize / 8u;
        d.groupCountY = kWeatherMapSize / 8u;
        d.groupCountZ = 1u;
        cmd.DispatchCompute(d);
    }
    cmd.UavBarrier(target);
    cmd.Transition(target, rhi::ResourceState::AllShaderRead);
}

} // namespace caelum::render
