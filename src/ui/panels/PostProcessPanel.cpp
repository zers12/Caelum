#include "ui/panels/PostProcessPanel.h"
#include "ui/DockLayoutBuilder.h"
#include <imgui.h>

namespace caelum::ui {

void PostProcessPanel::Draw(AuthoringUiContext& ctx, float timeSeconds) {
    const int pushed = ctx.tutorial->PushHighlightStyleIfNeeded(TutorialTarget::PostProcess, timeSeconds);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, pushed > 0 ? 2.0f : 1.0f);

    if (ImGui::Begin(DockLayoutBuilder::kPanelPostProcess)) {
        const bool disabled = ctx.tutorial->ShouldDisableTarget(TutorialTarget::PostProcess);
        ImGui::BeginDisabled(disabled);

        model::PostProcessParams& pp = ctx.sandbox->MutableActiveState().postProcess;
        bool edited = false;

        edited |= ImGui::SliderFloat("Bloom Threshold", &pp.bloomThreshold, 0.2f, 5.0f, "%.2f");
        edited |= ImGui::SliderFloat("Bloom Intensity", &pp.bloomIntensity, 0.0f, 1.0f, "%.2f");
        edited |= ImGui::SliderFloat("Exposure (EV)", &pp.exposureEv, -6.0f, 3.0f, "%+.2f EV");

        const char* tmItems[] = {"GT Tonemap (Uchimura)", "ACES Fitted", "Linear (No Tonemap)"};
        int tmIdx = static_cast<int>(pp.tonemapMethod);
        if (ImGui::Combo("Tonemap", &tmIdx, tmItems, 3)) {
            pp.tonemapMethod = static_cast<model::TonemapMethod>(tmIdx);
            edited = true;
        }

        if (edited) {
            ctx.tutorial->NotifyTargetInteracted(TutorialTarget::PostProcess);
        }

        ImGui::EndDisabled();
    }
    ImGui::End();

    ImGui::PopStyleVar();
    TutorialController::PopHighlightStyle(pushed);
}

} // namespace caelum::ui
