#pragma once

#include <imgui.h>

namespace caelum::ui {

class DockLayoutBuilder {
public:
    static constexpr const char* kPanelGenerative = "Generative & Presets";
    static constexpr const char* kPanelWeatherMap = "Cloud Weather Map";
    static constexpr const char* kPanelVerticalProfile = "Vertical Profile";
    static constexpr const char* kPanelViewport = "Viewport";
    static constexpr const char* kPanelCloudLighting = "Cloud Lighting";
    static constexpr const char* kPanelAtmosphereSun = "Atmosphere & Sun";
    static constexpr const char* kPanelPostProcess = "Post Process";
    static constexpr const char* kPanelDiagnostics = "Diagnostics & Logs";

    static void BuildDefaultLayout(ImGuiID dockspaceId, const ImVec2& dockspaceSize);
};

} // namespace caelum::ui
