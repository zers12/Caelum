#include "ui/panels/AtmosphereSunPanel.h"
#include "model/CloudPresetLibrary.h"
#include "ui/DockLayoutBuilder.h"
#include <imgui.h>

namespace caelum::ui {

void AtmosphereSunPanel::Draw(AuthoringUiContext& ctx, float timeSeconds) {
    const int pushed = ctx.tutorial->PushHighlightStyleIfNeeded(TutorialTarget::AtmosphereSun, timeSeconds);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, pushed > 0 ? 2.0f : 1.0f);

    if (ImGui::Begin(DockLayoutBuilder::kPanelAtmosphereSun)) {
        const bool disabled = ctx.tutorial->ShouldDisableTarget(TutorialTarget::AtmosphereSun);
        ImGui::BeginDisabled(disabled);

        model::CloudDocumentState& state = ctx.sandbox->MutableActiveState();
        model::AtmosphereSunParams& atmos = state.atmosphere;
        bool edited = false;

        const char* todItems[] = {"Custom", "Morning", "Noon", "Sunset"};
        int todIdx = static_cast<int>(atmos.preset);
        if (ImGui::Combo("Time Preset", &todIdx, todItems, 4)) {
            atmos.preset = static_cast<model::TimeOfDayPreset>(todIdx);
            model::CloudPresetLibrary::ApplyTimeOfDayPreset(atmos.preset, atmos, state.postProcess);
            edited = true;
        }

        if (ImGui::SliderFloat("Sun Zenith", &atmos.sunZenithDeg, 2.0f, 94.0f, "%.1f deg")) {
            atmos.preset = model::TimeOfDayPreset::Custom;
            edited = true;
        }
        if (ImGui::SliderFloat("Sun Azimuth", &atmos.sunAzimuthDeg, 0.0f, 360.0f, "%.1f deg")) {
            atmos.preset = model::TimeOfDayPreset::Custom;
            edited = true;
        }
        edited |= ImGui::SliderFloat("Sun Disk Size", &atmos.sunDiskAngularRadiusDeg, 0.15f, 2.5f, "%.2f deg");
        edited |= ImGui::SliderFloat("Sun Illuminance", &atmos.sunIlluminance, 2.0f, 60.0f, "%.1f");
        edited |= ImGui::SliderFloat("Mie Turbidity", &atmos.mieTurbidity, 0.5f, 4.0f, "%.2f");
        edited |= ImGui::SliderFloat("Ground Albedo", &atmos.groundAlbedo, 0.02f, 0.65f, "%.2f");

        if (edited) {
            ctx.actions.atmosphereChanged = true;
            ctx.tutorial->NotifyTargetInteracted(TutorialTarget::AtmosphereSun);
        }

        ImGui::EndDisabled();
    }
    ImGui::End();

    ImGui::PopStyleVar();
    TutorialController::PopHighlightStyle(pushed);
}

} // namespace caelum::ui
