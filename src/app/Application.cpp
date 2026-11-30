#include "app/Application.h"
#include "core/PngImageWriter.h"
#include "model/CloudPresetLibrary.h"
#include "rhi/ICommandContext.h"
#include "rhi/RhiFactory.h"
#include "ui/UiTextureHandle.h"
#include <algorithm>
#include <vector>

namespace caelum::app {

Application::Application() = default;

Application::~Application() {
    Shutdown();
}

int Application::Run(HINSTANCE instance, const AppLaunchOptions& options) {
    Initialize(instance, options);

    if (options.sunsetDemo) {
        model::CloudDocumentState& st = m_sandbox.MutableActiveState();
        model::CloudPresetLibrary::ApplyTimeOfDayPreset(model::TimeOfDayPreset::Sunset, st.atmosphere, st.postProcess);
        st.atmosphere.sunAzimuthDeg = 86.0f; // In HLSL atan2(z, x): +Z camera forward = 90 deg azimuth
        st.atmosphere.sunZenithDeg = 80.5f;
        st.atmosphere.sunDiskAngularRadiusDeg = 0.95f;
    }
    if (options.singleCloudDemo) {
        m_sandbox.EnterSingleCloudMode();
    }

    uint32_t frameCount = 0;
    while (m_window.PumpMessages()) {
        RenderFrame();
        ++frameCount;
        if ((options.smokeTest || options.bakeTest || !options.capturePngPath.empty()) &&
            frameCount >= options.smokeTestFrames) {
            break;
        }
    }

    int exitCode = 0;
    if (!options.capturePngPath.empty() && m_swapChain) {
        std::vector<uint8_t> rgba8;
        uint32_t capW = 0;
        uint32_t capH = 0;
        const bool capOk = m_swapChain->CaptureLastPresentedRgba8(rgba8, capW, capH) &&
                           core::PngImageWriter::SaveRgba8(
                               std::filesystem::path(options.capturePngPath), capW, capH, rgba8);
        if (!capOk) {
            exitCode = 1;
        }
    }
    if (options.bakeTest) {
        model::CloudDocumentState& st = m_sandbox.MutableActiveState();
        st.bakeExport.outputName = "smoke_test";
        const std::filesystem::path exportDir = ResolveWorkspaceRoot() / "_artifacts" / "exports";
        const bool ok = m_volumeBaker.BakeAndExport(
            *m_device,
            st,
            false,
            m_pipeline.GetActiveWeatherMap(false),
            m_pipeline.GetVerticalProfileLut(),
            exportDir,
            m_logBuffer);
        if (!ok) {
            exitCode = 1;
        }
    }

    if ((options.smokeTest || options.bakeTest) && m_logBuffer.GetErrorCount() > 0) {
        exitCode = 1;
    }

    Shutdown();
    return exitCode;
}

void Application::Initialize(HINSTANCE instance, const AppLaunchOptions& options) {
    constexpr uint32_t kInitialWindowWidth = 1600;
    constexpr uint32_t kInitialWindowHeight = 920;
    constexpr uint32_t kInitialViewportWidth = 960;
    constexpr uint32_t kInitialViewportHeight = 600;

    const bool showWindow = !(options.smokeTest || options.bakeTest);
    m_window.Initialize(
        instance,
        L"Caelum - Volumetric Cloud Authoring Tool",
        kInitialWindowWidth,
        kInitialWindowHeight,
        showWindow);

    m_device = rhi::CreateDevice(rhi::BackendType::D3D12);

    rhi::SwapChainDesc scDesc;
    scDesc.nativeWindowHandle = m_window.GetNativeHandle();
    scDesc.width = m_window.GetWidth();
    scDesc.height = m_window.GetHeight();
    scDesc.bufferCount = rhi::kDefaultFramesInFlight;
    scDesc.format = rhi::TextureFormat::R8G8B8A8Unorm;
    m_swapChain = m_device->CreateSwapChain(scDesc);

    m_shaderCompiler = shader::CreateDxcCompiler();
    const std::filesystem::path shaderDir = shader::ResolveShaderDirectory();
    m_hotReloader.Initialize(shaderDir);
    m_gpuProfiler = m_device->CreateGpuProfiler();

    m_pipeline.Initialize(
        *m_device,
        kInitialViewportWidth,
        kInitialViewportHeight,
        *m_shaderCompiler,
        shaderDir,
        m_logBuffer);

    m_volumeBaker.Initialize(*m_device, *m_shaderCompiler, shaderDir, m_logBuffer);
    m_imgui.Initialize(m_window.GetNativeHandle(), *m_device, *m_swapChain);

    m_window.SetResizeCallback([this](uint32_t width, uint32_t height) {
        if (width > 0 && height > 0 && m_swapChain) {
            m_swapChain->Resize(width, height);
        }
    });

    model::CloudDocumentState& initState = m_sandbox.MutableActiveState();
    model::CloudPresetLibrary::ApplyTimeOfDayPreset(model::TimeOfDayPreset::Morning, initState.atmosphere, initState.postProcess);

    m_pendingActions.desiredViewportWidth = kInitialViewportWidth;
    m_pendingActions.desiredViewportHeight = kInitialViewportHeight;
    m_lastFrameTime = std::chrono::high_resolution_clock::now();
    m_logBuffer.AddInfo("System", "Initialized Caelum authoring environment (" + m_device->GetAdapterNameUtf8() + ").");
}

void Application::Shutdown() {
    m_window.SetResizeCallback(nullptr);
    if (m_device) {
        m_device->WaitIdle();
    }

    m_imgui.Shutdown();
    m_volumeBaker.Shutdown();
    m_pipeline.Shutdown();
    m_gpuProfiler.reset();
    m_swapChain.reset();
    m_shaderCompiler.reset();
    m_device.reset();
    m_window.Shutdown();
}

void Application::RenderFrame() {
    const auto now = std::chrono::high_resolution_clock::now();
    const float dt = std::clamp(std::chrono::duration<float>(now - m_lastFrameTime).count(), 0.0005f, 0.1f);
    m_lastFrameTime = now;
    m_elapsedSeconds += dt;

    if (m_hotReloader.PollModifiedFiles(dt) || m_pendingActions.requestReloadShaders) {
        m_pendingActions.requestReloadShaders = false;
        m_device->WaitIdle();
        bool allOk = m_pipeline.ReloadAllShaders(*m_device, *m_shaderCompiler, m_hotReloader.GetShaderDirectory(), m_logBuffer);
        allOk &= m_volumeBaker.ReloadShaders(*m_device, *m_shaderCompiler, m_hotReloader.GetShaderDirectory(), m_logBuffer);
        if (allOk) {
            m_logBuffer.AddInfo("HotReload", "All HLSL shaders compiled and updated cleanly.");
        } else {
            m_logBuffer.AddWarning("HotReload", "One or more shaders failed to compile; keeping previous valid pipelines.");
        }
    }

    if (m_pendingActions.requestBakeVolume) {
        m_pendingActions.requestBakeVolume = false;
        const std::filesystem::path exportDir = ResolveWorkspaceRoot() / "_artifacts" / "exports";
        const bool isSingle = m_sandbox.IsSingleCloudMode();
        m_volumeBaker.BakeAndExport(
            *m_device,
            m_sandbox.ActiveState(),
            isSingle,
            m_pipeline.GetActiveWeatherMap(isSingle),
            m_pipeline.GetVerticalProfileLut(),
            exportDir,
            m_logBuffer);
    }

    const model::CloudDocumentState& preState = m_sandbox.ActiveState();
    m_pipeline.EnsureViewportTargets(
        *m_device,
        m_pendingActions.desiredViewportWidth,
        m_pendingActions.desiredViewportHeight,
        preState.quality.resolutionScale);

    if (m_pendingActions.requestResetCamera) {
        m_camera.Reset();
        m_pipeline.ResetTemporalHistory();
    }

    const float orbitAlt = preState.verticalProfile.baseAltitudeMeters + preState.verticalProfile.layerThicknessMeters * 0.42f;
    m_camera.Update(
        m_pendingActions.viewportInput,
        m_sandbox.IsSingleCloudMode(),
        orbitAlt,
        dt,
        m_pipeline.GetViewportWidth(),
        m_pipeline.GetViewportHeight());

    if (preState.lighting.animateWind) {
        m_windScrollMeters += preState.verticalProfile.windSpeedMps * dt;
    }

    const uint32_t backBufferIndex = m_swapChain->GetCurrentBackBufferIndex();
    rhi::ICommandContext& cmd = m_device->BeginFrame(*m_swapChain);
    m_gpuProfiler->BeginFrame(backBufferIndex);

    m_imgui.BeginFrame();

    ui::AuthoringUiContext uiCtx;
    uiCtx.sandbox = &m_sandbox;
    uiCtx.tutorial = &m_tutorial;
    uiCtx.logBuffer = &m_logBuffer;
    uiCtx.viewportTexture = ui::UiTextureHandle::FromRhiTexture(m_pipeline.GetViewportTexture());

    const rhi::ITexture* weatherPreview = m_pipeline.GetWeatherMapPreviewTexture(m_sandbox.IsSingleCloudMode());
    const model::WeatherChannel activeChannel = m_sandbox.ActiveState().brush.activeChannel;
    if (activeChannel == model::WeatherChannel::CompositeRgb) {
        uiCtx.weatherMapPreviewTexture = ui::UiTextureHandle::FromRhiTexture(weatherPreview);
    } else {
        uiCtx.weatherMapPreviewTexture =
            ui::UiTextureHandle::FromRhiTextureChannel(weatherPreview, static_cast<uint32_t>(activeChannel));
    }

    uiCtx.adapterNameUtf8 = m_device->GetAdapterNameUtf8();
    uiCtx.renderWidth = m_pipeline.GetViewportWidth();
    uiCtx.renderHeight = m_pipeline.GetViewportHeight();
    uiCtx.raymarchWidth = m_pipeline.GetRaymarchWidth();
    uiCtx.raymarchHeight = m_pipeline.GetRaymarchHeight();
    uiCtx.totalGpuMs = m_gpuProfiler->GetTotalGpuMs();
    for (const auto& t : m_gpuProfiler->GetTimings()) {
        uiCtx.passTimings.push_back(ui::PassTimingView{t.name, t.milliseconds});
    }

    m_workspaceUi.BuildUi(uiCtx, m_elapsedSeconds);
    const model::AuthoringActions frameActions = uiCtx.actions;

    m_pipeline.RecordFrame(
        cmd,
        backBufferIndex,
        m_monotonicFrame,
        m_elapsedSeconds,
        m_windScrollMeters,
        m_sandbox,
        frameActions,
        m_camera,
        *m_gpuProfiler,
        m_logBuffer);

    {
        rhi::ScopedGpuPass uiPass(*m_gpuProfiler, cmd, "ImGui Docking UI");
        const float clearColor[4] = {0.06f, 0.08f, 0.11f, 1.0f};
        cmd.BeginSwapChainPass(*m_swapChain, clearColor);
        m_imgui.Render(cmd);
        cmd.EndSwapChainPass(*m_swapChain);
    }

    m_gpuProfiler->EndFrame(cmd);
    m_device->SubmitAndPresent(*m_swapChain, true);

    m_pendingActions = frameActions;
    ++m_monotonicFrame;
}

std::filesystem::path Application::ResolveWorkspaceRoot() const {
    const std::filesystem::path shaderDir = m_hotReloader.GetShaderDirectory();
    if (shaderDir.has_parent_path()) {
        return shaderDir.parent_path();
    }
    return std::filesystem::current_path();
}

} // namespace caelum::app
