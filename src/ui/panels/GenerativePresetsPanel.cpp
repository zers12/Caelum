#include "ui/panels/GenerativePresetsPanel.h"
#include "model/CloudPresetLibrary.h"
#include "ui/DockLayoutBuilder.h"
#include <imgui.h>

namespace caelum::ui {

void GenerativePresetsPanel::Draw(AuthoringUiContext& ctx, float timeSeconds) {
    const int pushed = ctx.tutorial->PushHighlightStyleIfNeeded(TutorialTarget::GenerativePresets, timeSeconds);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, pushed > 0 ? 2.0f : 1.0f);

    if (ImGui::Begin(DockLayoutBuilder::kPanelGenerative)) {
        model::CloudDocumentState& state = ctx.sandbox->MutableActiveState();
        model::GenerativeParams& gen = state.generative;
        bool edited = false;

        bool regenerateBase = false;

        const char* typeItems[] = {"Stratus (Low Sheet)", "Stratocumulus", "Cumulus (Fair Weather)", "Cumulonimbus (Tower)"};
        int typeIdx = static_cast<int>(gen.baseCloudType);
        if (ImGui::Combo("Cloud Type", &typeIdx, typeItems, 4)) {
            gen.baseCloudType = static_cast<model::BaseCloudType>(typeIdx);
            model::CloudPresetLibrary::ApplyBaseTypeProfile(gen.baseCloudType, state.verticalProfile);
            ctx.actions.verticalProfileChanged = true;
            regenerateBase = true;
            edited = true;
        }

        if (ImGui::SliderFloat("Coverage Rate", &gen.coverage, 0.0f, 1.0f, "%.2f")) {
            regenerateBase = true;
            edited = true;
        }
        if (ImGui::SliderFloat("FBM Frequency", &gen.baseFrequency, 1.0f, 8.0f, "%.2f")) {
            regenerateBase = true;
            edited = true;
        }
        if (ImGui::SliderFloat("Type Variation", &gen.typeVariation, 0.0f, 1.0f, "%.2f")) {
            regenerateBase = true;
            edited = true;
        }

        int seedInt = static_cast<int>(gen.seed);
        if (ImGui::InputInt("Noise Seed", &seedInt)) {
            gen.seed = static_cast<uint32_t>(seedInt < 0 ? 0 : seedInt);
            regenerateBase = true;
            edited = true;
        }

        if (regenerateBase) {
            ctx.actions.requestGenerateBaseMap = true;
        }

        ImGui::Spacing();
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.18f, 0.46f, 0.72f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.24f, 0.56f, 0.86f, 1.0f));
        if (ImGui::Button("Generate Base Map", ImVec2(-1.0f, 28.0f))) {
            ctx.actions.requestGenerateBaseMap = true;
            edited = true;
        }
        ImGui::PopStyleColor(2);

        ImGui::SeparatorText("Quick Cloudscape Presets");
        const model::CloudPresetId presets[4] = {
            model::CloudPresetId::OvercastStratocumulus,
            model::CloudPresetId::ScatteredCumulus,
            model::CloudPresetId::CalmStratus,
            model::CloudPresetId::StormCumulonimbus
        };
        const float btnWidth = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
        for (int i = 0; i < 4; ++i) {
            if (i % 2 == 1) {
                ImGui::SameLine();
            }
            if (ImGui::Button(model::CloudPresetLibrary::GetCloudPresetName(presets[i]), ImVec2(btnWidth, 0.0f))) {
                model::CloudPresetLibrary::ApplyCloudPreset(presets[i], state);
                ctx.actions.requestGenerateBaseMap = true;
                ctx.actions.verticalProfileChanged = true;
                edited = true;
            }
        }

        if (edited) {
            ctx.tutorial->NotifyTargetInteracted(TutorialTarget::GenerativePresets);
        }
    }
    ImGui::End();

    ImGui::PopStyleVar();
    TutorialController::PopHighlightStyle(pushed);
}

} // namespace caelum::ui
