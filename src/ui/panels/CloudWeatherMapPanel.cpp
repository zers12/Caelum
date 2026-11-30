#include "ui/panels/CloudWeatherMapPanel.h"
#include "core/MathTypes.h"
#include "ui/DockLayoutBuilder.h"
#include <imgui.h>
#include <algorithm>

namespace caelum::ui {

void CloudWeatherMapPanel::Draw(AuthoringUiContext& ctx, float timeSeconds) {
    const int pushed = ctx.tutorial->PushHighlightStyleIfNeeded(TutorialTarget::CloudWeatherMap, timeSeconds);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, pushed > 0 ? 2.0f : 1.0f);

    if (ImGui::Begin(DockLayoutBuilder::kPanelWeatherMap)) {
        model::WeatherBrushParams& brush = ctx.sandbox->MutableActiveState().brush;
        bool edited = false;

        ImGui::TextUnformatted("Edit / View Channel:");
        int ch = static_cast<int>(brush.activeChannel);
        edited |= ImGui::RadioButton("Coverage (R)", &ch, static_cast<int>(model::WeatherChannel::Coverage));
        ImGui::SameLine();
        edited |= ImGui::RadioButton("Type (G)", &ch, static_cast<int>(model::WeatherChannel::Type));
        edited |= ImGui::RadioButton("Density Scale (B)", &ch, static_cast<int>(model::WeatherChannel::DensityScale));
        ImGui::SameLine();
        edited |= ImGui::RadioButton("RGB View", &ch, static_cast<int>(model::WeatherChannel::CompositeRgb));
        brush.activeChannel = static_cast<model::WeatherChannel>(ch);

        // 2D Weather Map interactive brush preview
        const float availW = std::max(ImGui::GetContentRegionAvail().x, 96.0f);
        const float previewSize = std::min(availW, 220.0f);
        const float offsetX = (availW - previewSize) * 0.5f;
        if (offsetX > 0.0f) {
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + offsetX);
        }

        const ImVec2 imageMin = ImGui::GetCursorScreenPos();
        const ImVec2 imageMax(imageMin.x + previewSize, imageMin.y + previewSize);

        if (ctx.weatherMapPreviewTexture.IsValid()) {
            ImGui::Image(ctx.weatherMapPreviewTexture.ToImTextureId(), ImVec2(previewSize, previewSize));
        } else {
            ImGui::Dummy(ImVec2(previewSize, previewSize));
        }

        ImGui::SetCursorScreenPos(imageMin);
        ImGui::InvisibleButton("##WeatherPaintCanvas", ImVec2(previewSize, previewSize), ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
        const bool canvasHovered = ImGui::IsItemHovered();
        const bool canvasActive = ImGui::IsItemActive();

        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddRect(imageMin, imageMax, IM_COL32(95, 115, 145, 220), 2.0f);

        if (canvasHovered || canvasActive) {
            const ImVec2 mp = ImGui::GetIO().MousePos;
            const float u = core::ClampFloat((mp.x - imageMin.x) / previewSize, 0.0f, 1.0f);
            const float v = core::ClampFloat((mp.y - imageMin.y) / previewSize, 0.0f, 1.0f);

            const float radiusPx = brush.brushRadius * previewSize;
            dl->AddCircle(mp, radiusPx, IM_COL32(255, 220, 90, 230), 32, 1.6f);
            dl->AddCircle(mp, radiusPx * (1.0f - brush.brushFalloff), IM_COL32(255, 255, 255, 120), 24, 1.0f);

            const bool leftPaint = ImGui::IsMouseDown(ImGuiMouseButton_Left);
            const bool rightErase = ImGui::IsMouseDown(ImGuiMouseButton_Right);
            if ((leftPaint || rightErase) && brush.activeChannel != model::WeatherChannel::CompositeRgb) {
                brush.eraseMode = rightErase;
                ctx.actions.hasWeatherBrushStroke = true;
                ctx.actions.weatherBrushUv = core::Float2{u, v};
                edited = true;
            }
        }

        if (brush.activeChannel == model::WeatherChannel::CompositeRgb) {
            ImGui::TextDisabled("Select R, G, or B channel above to paint.");
        } else {
            ImGui::TextDisabled("LMB: Paint Channel  |  RMB: Erase to 0");
        }

        edited |= ImGui::SliderFloat("Brush Size", &brush.brushRadius, 0.015f, 0.30f, "%.3f");
        edited |= ImGui::SliderFloat("Falloff", &brush.brushFalloff, 0.05f, 0.95f, "%.2f");
        edited |= ImGui::SliderFloat("Strength", &brush.brushStrength, 0.05f, 1.0f, "%.2f");
        edited |= ImGui::SliderFloat("Paint Value", &brush.targetValue, 0.0f, 1.0f, "%.2f");
        edited |= ImGui::SliderFloat("Simplex Jitter", &brush.jitterStrength, 0.0f, 0.85f, "%.2f");
        edited |= ImGui::SliderFloat("Jitter Freq", &brush.jitterFrequency, 3.0f, 32.0f, "%.1f");

        if (brush.activeChannel == model::WeatherChannel::DensityScale) {
            ImGui::TextColored(ImVec4(0.75f, 0.86f, 1.0f, 0.9f), "Edge fade & wispy bias protect cloud silhouettes.");
        }

        if (edited) {
            ctx.tutorial->NotifyTargetInteracted(TutorialTarget::CloudWeatherMap);
        }
    }
    ImGui::End();

    ImGui::PopStyleVar();
    TutorialController::PopHighlightStyle(pushed);
}

} // namespace caelum::ui
