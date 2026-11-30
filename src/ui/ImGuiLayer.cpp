#include "ui/ImGuiLayer.h"
#include <imgui.h>
#include <imgui_impl_win32.h>

namespace caelum::ui {

ImGuiLayer::~ImGuiLayer() {
    Shutdown();
}

void ImGuiLayer::Initialize(void* nativeWindowHandle, rhi::IDevice& device, const rhi::ISwapChain& swapChain) {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();

    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.IniFilename = nullptr; // Deterministic layout via DockLayoutBuilder without stray ini files in workspace

    ApplyAuthoringTheme();
    ImGui_ImplWin32_Init(nativeWindowHandle);
    m_rhiBackend = device.CreateImGuiBackend(nativeWindowHandle, swapChain);
    m_initialized = true;
}

void ImGuiLayer::Shutdown() {
    if (!m_initialized) {
        return;
    }
    if (m_rhiBackend) {
        m_rhiBackend->Shutdown();
        m_rhiBackend.reset();
    }
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    m_initialized = false;
}

void ImGuiLayer::BeginFrame() {
    if (m_rhiBackend) {
        m_rhiBackend->BeginFrame();
    }
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();
}

void ImGuiLayer::Render(rhi::ICommandContext& cmd) {
    ImGui::Render();
    if (m_rhiBackend) {
        m_rhiBackend->Render(cmd);
    }
}

void ImGuiLayer::ApplyAuthoringTheme() {
    ImGui::StyleColorsDark();
    ImGuiStyle& s = ImGui::GetStyle();
    s.WindowRounding = 4.0f;
    s.FrameRounding = 3.0f;
    s.GrabRounding = 3.0f;
    s.TabRounding = 3.0f;
    s.FramePadding = ImVec2(6.0f, 4.0f);
    s.ItemSpacing = ImVec2(7.0f, 5.0f);

    ImVec4* c = s.Colors;
    c[ImGuiCol_WindowBg] = ImVec4(0.11f, 0.13f, 0.16f, 1.00f);
    c[ImGuiCol_TitleBg] = ImVec4(0.08f, 0.10f, 0.13f, 1.00f);
    c[ImGuiCol_TitleBgActive] = ImVec4(0.14f, 0.22f, 0.32f, 1.00f);
    c[ImGuiCol_FrameBg] = ImVec4(0.16f, 0.19f, 0.24f, 1.00f);
    c[ImGuiCol_FrameBgHovered] = ImVec4(0.22f, 0.28f, 0.36f, 1.00f);
    c[ImGuiCol_SliderGrab] = ImVec4(0.32f, 0.62f, 0.90f, 1.00f);
    c[ImGuiCol_Header] = ImVec4(0.20f, 0.34f, 0.50f, 0.85f);
    c[ImGuiCol_Tab] = ImVec4(0.13f, 0.17f, 0.23f, 1.00f);
    c[ImGuiCol_TabSelected] = ImVec4(0.22f, 0.38f, 0.58f, 1.00f);
}

} // namespace caelum::ui
