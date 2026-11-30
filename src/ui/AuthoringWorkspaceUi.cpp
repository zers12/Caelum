#include "ui/AuthoringWorkspaceUi.h"
#include "ui/DockLayoutBuilder.h"
#include <imgui.h>
#include <imgui_internal.h>

namespace caelum::ui {

void AuthoringWorkspaceUi::BuildUi(AuthoringUiContext& ctx, float timeSeconds) {
    DrawMainMenuBar(ctx);

    if (ImGui::IsKeyPressed(ImGuiKey_F5)) {
        ctx.actions.requestReloadShaders = true;
    }

    ImGuiViewport* mainViewport = ImGui::GetMainViewport();
    const ImGuiID dockspaceId = ImHashStr("Root_DockSpace");

    if (!m_dockInitialized || ctx.actions.requestResetDockLayout || ImGui::DockBuilderGetNode(dockspaceId) == nullptr) {
        DockLayoutBuilder::BuildDefaultLayout(dockspaceId, mainViewport->WorkSize);
        m_dockInitialized = true;
        ctx.actions.requestResetDockLayout = false;
    }

    ImGui::DockSpaceOverViewport(dockspaceId, mainViewport, ImGuiDockNodeFlags_None);

    m_generativePanel.Draw(ctx, timeSeconds);
    m_weatherMapPanel.Draw(ctx, timeSeconds);
    m_verticalProfilePanel.Draw(ctx, timeSeconds);
    m_viewportPanel.Draw(ctx);
    m_cloudLightingPanel.Draw(ctx, timeSeconds);
    m_atmosphereSunPanel.Draw(ctx, timeSeconds);
    m_postProcessPanel.Draw(ctx, timeSeconds);
    m_diagnosticsPanel.Draw(ctx, timeSeconds);
}

void AuthoringWorkspaceUi::DrawMainMenuBar(AuthoringUiContext& ctx) {
    if (ImGui::BeginMainMenuBar()) {
        if (ImGui::BeginMenu("File")) {
            if (ImGui::MenuItem("Export Cloud Volume (.cvol)")) {
                ctx.actions.requestBakeVolume = true;
            }
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("View")) {
            if (ImGui::MenuItem("Reset 4-Pane Dock Layout")) {
                ctx.actions.requestResetDockLayout = true;
            }
            if (ImGui::MenuItem("Reset Viewport Camera")) {
                ctx.actions.requestResetCamera = true;
            }
            if (ImGui::MenuItem("Reload HLSL Shaders", "F5")) {
                ctx.actions.requestReloadShaders = true;
            }
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Help")) {
            if (ImGui::MenuItem("Restart Interactive Tutorial")) {
                ctx.tutorial->Restart();
            }
            ImGui::EndMenu();
        }

        ImGui::Separator();
        ImGui::TextDisabled("Caelum Volumetric Cloud Authoring  |  WASD+RMB: Free Look  |  Alt+LMB: Single Cloud Orbit");
        ImGui::EndMainMenuBar();
    }
}

} // namespace caelum::ui
