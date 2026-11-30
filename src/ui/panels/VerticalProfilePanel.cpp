#include "ui/panels/VerticalProfilePanel.h"
#include "ui/DockLayoutBuilder.h"
#include <imgui.h>

namespace caelum::ui {

void VerticalProfilePanel::Draw(AuthoringUiContext& ctx, float timeSeconds) {
    const int pushed = ctx.tutorial->PushHighlightStyleIfNeeded(TutorialTarget::VerticalProfile, timeSeconds);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, pushed > 0 ? 2.0f : 1.0f);

    if (ImGui::Begin(DockLayoutBuilder::kPanelVerticalProfile)) {
        model::VerticalProfileParams& vp = ctx.sandbox->MutableActiveState().verticalProfile;
        bool edited = false;

        ImGui::Checkbox("Show Cloud Type Altitude Zones", &vp.showAltitudeGuides);
        if (m_curveWidget.Draw("##VerticalProfileCurve", vp, 195.0f)) {
            ctx.actions.verticalProfileChanged = true;
            edited = true;
        }
        ImGui::TextDisabled("Drag points | Double-click: Add | Right-click: Remove");

        edited |= ImGui::SliderFloat("Base Altitude (m)", &vp.baseAltitudeMeters, 200.0f, 5000.0f, "%.0f m");
        edited |= ImGui::SliderFloat("Layer Scale (m)", &vp.layerThicknessMeters, 500.0f, 7000.0f, "%.0f m");
        edited |= ImGui::SliderFloat("Anvil Bias", &vp.anvilBias, 0.0f, 1.0f, "%.2f");
        edited |= ImGui::SliderFloat("Wind Skew (m)", &vp.windSkewMeters, 0.0f, 1200.0f, "%.0f m");
        edited |= ImGui::SliderFloat("Wind Dir (deg)", &vp.windDirectionDeg, 0.0f, 360.0f, "%.0f");
        edited |= ImGui::SliderFloat("Wind Speed", &vp.windSpeedMps, 0.0f, 60.0f, "%.1f m/s");

        if (edited) {
            ctx.actions.cloudParamsChanged = true;
            ctx.tutorial->NotifyTargetInteracted(TutorialTarget::VerticalProfile);
        }
    }
    ImGui::End();

    ImGui::PopStyleVar();
    TutorialController::PopHighlightStyle(pushed);
}

} // namespace caelum::ui
