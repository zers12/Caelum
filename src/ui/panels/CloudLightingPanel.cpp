#include "ui/panels/CloudLightingPanel.h"
#include "ui/DockLayoutBuilder.h"
#include <imgui.h>

namespace caelum::ui {

void CloudLightingPanel::Draw(AuthoringUiContext& ctx, float timeSeconds) {
    const int pushed = ctx.tutorial->PushHighlightStyleIfNeeded(TutorialTarget::CloudLighting, timeSeconds);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, pushed > 0 ? 2.0f : 1.0f);

    if (ImGui::Begin(DockLayoutBuilder::kPanelCloudLighting)) {
        const bool disabled = ctx.tutorial->ShouldDisableTarget(TutorialTarget::CloudLighting);
        ImGui::BeginDisabled(disabled);

        model::CloudDocumentState& state = ctx.sandbox->MutableActiveState();
        model::CloudLightingParams& lit = state.lighting;
        model::RaymarchQualityParams& q = state.quality;
        bool edited = false;

        ImGui::SeparatorText("Volumetric Cloud Scattering & Phase");
        edited |= ImGui::SliderFloat("Extinction Scale", &lit.extinctionScale, 0.005f, 0.14f, "%.3f");
        edited |= ImGui::SliderFloat("Powder Effect", &lit.powderStrength, 0.0f, 1.5f, "%.2f");
        edited |= ImGui::SliderFloat("HG Forward g", &lit.hgForwardG, 0.10f, 0.92f, "%.2f");
        edited |= ImGui::SliderFloat("HG Backward g", &lit.hgBackwardG, -0.75f, -0.02f, "%.2f");
        edited |= ImGui::SliderFloat("Phase Blend", &lit.phaseBlend, 0.0f, 1.0f, "%.2f");
        edited |= ImGui::SliderFloat("Multi-Scattering", &lit.multipleScatteringStrength, 0.0f, 1.5f, "%.2f");
        edited |= ImGui::SliderFloat("Ambient Strength", &lit.ambientStrength, 0.0f, 1.5f, "%.2f");
        edited |= ImGui::SliderFloat("Detail Erosion", &lit.detailErosionStrength, 0.0f, 0.85f, "%.2f");
        edited |= ImGui::Checkbox("Animate Wind Scroll", &lit.animateWind);

        ImGui::SeparatorText("Runtime Optimization Preview");
        const char* resItems[] = {"1.0x Full (Authoring)", "0.5x Half-Res", "0.25x Quarter-Res"};
        int resIdx = static_cast<int>(q.resolutionScale);
        if (ImGui::Combo("Raymarch Res", &resIdx, resItems, 3)) {
            q.resolutionScale = static_cast<model::RaymarchResolutionScale>(resIdx);
            edited = true;
        }
        edited |= ImGui::SliderFloat("Near Step (m)", &q.nearStepMeters, 8.0f, 80.0f, "%.0f m");
        edited |= ImGui::SliderInt("Max Steps", &q.maxSteps, 24, 256);
        edited |= ImGui::Checkbox("Bayer 4x4 Dither", &q.enableBayerDither);
        ImGui::SameLine();
        edited |= ImGui::Checkbox("Blue Noise Jitter", &q.enableBlueNoiseJitter);
        edited |= ImGui::Checkbox("Temporal Reprojection", &q.enableTemporalBlend);

        if (edited) {
            ctx.actions.cloudParamsChanged = true;
            ctx.tutorial->NotifyTargetInteracted(TutorialTarget::CloudLighting);
        }

        ImGui::EndDisabled();
    }
    ImGui::End();

    ImGui::PopStyleVar();
    TutorialController::PopHighlightStyle(pushed);
}

} // namespace caelum::ui
