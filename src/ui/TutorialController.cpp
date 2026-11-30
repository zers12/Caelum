#include "ui/TutorialController.h"
#include <imgui.h>
#include <cmath>

namespace caelum::ui {

void TutorialController::Restart() {
    m_step = TutorialStep::Step1_GenerateBase;
    m_visible = true;
    m_stepSatisfied = false;
}

void TutorialController::AdvanceStep() {
    switch (m_step) {
    case TutorialStep::Step1_GenerateBase:
        m_step = TutorialStep::Step2_PaintWeatherMap;
        break;
    case TutorialStep::Step2_PaintWeatherMap:
        m_step = TutorialStep::Step3_VerticalProfile;
        break;
    case TutorialStep::Step3_VerticalProfile:
        m_step = TutorialStep::Step4_LightingAndSun;
        break;
    case TutorialStep::Step4_LightingAndSun:
        m_step = TutorialStep::Step5_ExportVolume;
        break;
    case TutorialStep::Step5_ExportVolume:
        m_step = TutorialStep::Completed;
        m_visible = false;
        break;
    case TutorialStep::Completed:
        break;
    }
    m_stepSatisfied = false;
}

bool TutorialController::IsTargetHighlighted(TutorialTarget target) const {
    if (!IsActive()) {
        return false;
    }
    switch (m_step) {
    case TutorialStep::Step1_GenerateBase:
        return target == TutorialTarget::GenerativePresets;
    case TutorialStep::Step2_PaintWeatherMap:
        return target == TutorialTarget::CloudWeatherMap;
    case TutorialStep::Step3_VerticalProfile:
        return target == TutorialTarget::VerticalProfile;
    case TutorialStep::Step4_LightingAndSun:
        return target == TutorialTarget::CloudLighting || target == TutorialTarget::AtmosphereSun;
    case TutorialStep::Step5_ExportVolume:
        return target == TutorialTarget::DiagnosticsExport;
    case TutorialStep::Completed:
        return false;
    }
    return false;
}

bool TutorialController::ShouldDisableTarget(TutorialTarget) const {
    // Keep all authoring panels interactive at all times; use border highlighting to guide focus without blocking edits.
    return false;
}

void TutorialController::NotifyTargetInteracted(TutorialTarget target) {
    if (IsTargetHighlighted(target)) {
        m_stepSatisfied = true;
    }
}

const char* TutorialController::GetStepTitle() const {
    switch (m_step) {
    case TutorialStep::Step1_GenerateBase:
        return "Step 1/5: Generate Cloudscape Base";
    case TutorialStep::Step2_PaintWeatherMap:
        return "Step 2/5: Paint Organic Weather Map";
    case TutorialStep::Step3_VerticalProfile:
        return "Step 3/5: Sculpt Vertical Profile LUT";
    case TutorialStep::Step4_LightingAndSun:
        return "Step 4/5: Tune Cloud Lighting & Sun";
    case TutorialStep::Step5_ExportVolume:
        return "Step 5/5: Bake Runtime Caelum Volume";
    case TutorialStep::Completed:
        return "Tutorial Complete";
    }
    return "";
}

const char* TutorialController::GetStepInstruction() const {
    switch (m_step) {
    case TutorialStep::Step1_GenerateBase:
        return "Start in [Generative & Presets] on the top-left. Adjust Coverage or click a Preset / [Generate Base Map] to build the FBM footprint.";
    case TutorialStep::Step2_PaintWeatherMap:
        return "Paint strokes inside [Cloud Weather Map]. Simplex boundary jitter creates organic cloud silhouettes without hard cylindrical edges.";
    case TutorialStep::Step3_VerticalProfile:
        return "Drag control points in [Vertical Profile] to align peak density with the altitude zone bands (Stratus / Cumulus / Cumulonimbus).";
    case TutorialStep::Step4_LightingAndSun:
        return "Adjust Powder, HG Phase, or Sun Zenith / Sunset presets on the right dock to inspect silver linings and sun occlusion.";
    case TutorialStep::Step5_ExportVolume:
        return "Click [Export Cloud Volume] in the bottom dock to pack a tight-AABB 3D volume (.cvol) ready for runtime up-rez.";
    case TutorialStep::Completed:
        return "";
    }
    return "";
}

int TutorialController::PushHighlightStyleIfNeeded(TutorialTarget target, float timeSeconds) const {
    if (!IsTargetHighlighted(target)) {
        return 0;
    }
    const float pulse = 0.55f + 0.45f * std::sin(timeSeconds * 4.5f);
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.98f, 0.76f, 0.18f, 0.65f + 0.35f * pulse));
    ImGui::PushStyleColor(ImGuiCol_TitleBgActive, ImVec4(0.42f, 0.31f, 0.08f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_TitleBg, ImVec4(0.32f, 0.24f, 0.07f, 0.95f));
    return 3;
}

void TutorialController::PopHighlightStyle(int pushedColors) {
    if (pushedColors > 0) {
        ImGui::PopStyleColor(pushedColors);
    }
}

} // namespace caelum::ui
