#include "ui/DockLayoutBuilder.h"
#include <imgui_internal.h>

namespace caelum::ui {

void DockLayoutBuilder::BuildDefaultLayout(ImGuiID dockspaceId, const ImVec2& dockspaceSize) {
    ImGui::DockBuilderRemoveNode(dockspaceId);
    ImGui::DockBuilderAddNode(dockspaceId, ImGuiDockNodeFlags_DockSpace);
    ImGui::DockBuilderSetNodeSize(dockspaceId, dockspaceSize);

    ImGuiID rootRemaining = dockspaceId;
    // Bottom_Dock (Ratio: 0.15)
    ImGuiID bottomDock = ImGui::DockBuilderSplitNode(rootRemaining, ImGuiDir_Down, 0.15f, nullptr, &rootRemaining);

    // Left_Dock (Ratio: 0.25 of total width)
    ImGuiID leftDock = ImGui::DockBuilderSplitNode(rootRemaining, ImGuiDir_Left, 0.25f, nullptr, &rootRemaining);

    // Right_Dock (Ratio: 0.25 of total width = 0.3333f of remaining 0.75 width; Center_Dock gets 0.50)
    ImGuiID centerDock = 0;
    ImGuiID rightDock = ImGui::DockBuilderSplitNode(rootRemaining, ImGuiDir_Right, 0.3333f, nullptr, &centerDock);

    // Left_Dock vertical stack: Top [Generative], Middle [Weather Map], Bottom [Vertical Profile]
    ImGuiID leftRemaining = leftDock;
    ImGuiID leftTop = ImGui::DockBuilderSplitNode(leftRemaining, ImGuiDir_Up, 0.31f, nullptr, &leftRemaining);
    ImGuiID leftBottom = 0;
    ImGuiID leftMiddle = ImGui::DockBuilderSplitNode(leftRemaining, ImGuiDir_Up, 0.52f, nullptr, &leftBottom);

    // Right_Dock vertical stack: Top [Cloud Lighting], Middle [Atmosphere & Sun], Bottom [Post Process]
    ImGuiID rightRemaining = rightDock;
    ImGuiID rightTop = ImGui::DockBuilderSplitNode(rightRemaining, ImGuiDir_Up, 0.40f, nullptr, &rightRemaining);
    ImGuiID rightBottom = 0;
    ImGuiID rightMiddle = ImGui::DockBuilderSplitNode(rightRemaining, ImGuiDir_Up, 0.55f, nullptr, &rightBottom);

    ImGui::DockBuilderDockWindow(kPanelGenerative, leftTop);
    ImGui::DockBuilderDockWindow(kPanelWeatherMap, leftMiddle);
    ImGui::DockBuilderDockWindow(kPanelVerticalProfile, leftBottom);

    ImGui::DockBuilderDockWindow(kPanelViewport, centerDock);

    ImGui::DockBuilderDockWindow(kPanelCloudLighting, rightTop);
    ImGui::DockBuilderDockWindow(kPanelAtmosphereSun, rightMiddle);
    ImGui::DockBuilderDockWindow(kPanelPostProcess, rightBottom);

    ImGui::DockBuilderDockWindow(kPanelDiagnostics, bottomDock);

    ImGui::DockBuilderFinish(dockspaceId);
}

} // namespace caelum::ui
