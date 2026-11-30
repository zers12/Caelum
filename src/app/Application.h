#pragma once

#include "app/Win32Window.h"
#include "bake/CloudVolumeBaker.h"
#include "core/LogBuffer.h"
#include "model/AuthoringActions.h"
#include "model/CloudSandboxSession.h"
#include "render/CloudFramePipeline.h"
#include "render/ViewportCamera.h"
#include "rhi/IDevice.h"
#include "rhi/IGpuProfiler.h"
#include "rhi/ISwapChain.h"
#include "shader/IShaderCompiler.h"
#include "shader/ShaderHotReloader.h"
#include "ui/AuthoringWorkspaceUi.h"
#include "ui/ImGuiLayer.h"
#include "ui/TutorialController.h"
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>

namespace caelum::app {

struct AppLaunchOptions {
    bool smokeTest = false;
    bool bakeTest = false;
    bool sunsetDemo = false;
    bool singleCloudDemo = false;
    uint32_t smokeTestFrames = 5;
    std::wstring capturePngPath;
};

class Application {
public:
    Application();
    ~Application();

    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;

    int Run(HINSTANCE instance, const AppLaunchOptions& options);

private:
    void Initialize(HINSTANCE instance, const AppLaunchOptions& options);
    void Shutdown();
    void RenderFrame();
    std::filesystem::path ResolveWorkspaceRoot() const;

    // Member declaration order enforces safe reverse-destruction (GPU resources released before m_device).
    Win32Window m_window;
    std::unique_ptr<rhi::IDevice> m_device;
    std::unique_ptr<rhi::ISwapChain> m_swapChain;
    std::unique_ptr<rhi::IGpuProfiler> m_gpuProfiler;
    std::unique_ptr<shader::IShaderCompiler> m_shaderCompiler;
    shader::ShaderHotReloader m_hotReloader;

    core::LogBuffer m_logBuffer;
    model::CloudSandboxSession m_sandbox;
    ui::TutorialController m_tutorial;
    ui::AuthoringWorkspaceUi m_workspaceUi;
    render::ViewportCamera m_camera;
    render::CloudFramePipeline m_pipeline;
    bake::CloudVolumeBaker m_volumeBaker;
    ui::ImGuiLayer m_imgui;

    model::AuthoringActions m_pendingActions;
    std::chrono::high_resolution_clock::time_point m_lastFrameTime{};
    float m_elapsedSeconds = 0.0f;
    float m_windScrollMeters = 0.0f;
    uint32_t m_monotonicFrame = 0;
};

} // namespace caelum::app
