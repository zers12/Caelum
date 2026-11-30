#include "ui/widgets/VerticalProfileCurveWidget.h"
#include "core/MathTypes.h"
#include "model/VerticalProfileCurve.h"
#include <imgui.h>
#include <algorithm>
#include <cstdio>

namespace caelum::ui {

bool VerticalProfileCurveWidget::Draw(const char* id, model::VerticalProfileParams& params, float canvasHeight) {
    bool changed = false;
    ImDrawList* drawList = ImGui::GetWindowDrawList();

    const float availWidth = std::max(ImGui::GetContentRegionAvail().x, 120.0f);
    const ImVec2 canvasPos = ImGui::GetCursorScreenPos();
    const ImVec2 canvasSize(availWidth, canvasHeight);
    const ImVec2 canvasMax(canvasPos.x + canvasSize.x, canvasPos.y + canvasSize.y);

    ImGui::InvisibleButton(id, canvasSize, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
    const bool hovered = ImGui::IsItemHovered();
    const ImGuiIO& io = ImGui::GetIO();

    drawList->AddRectFilled(canvasPos, canvasMax, IM_COL32(20, 24, 31, 255), 4.0f);

    auto toScreen = [&](float densityX, float altitudeY) -> ImVec2 {
        const float pad = 8.0f;
        const float w = canvasSize.x - pad * 2.0f;
        const float h = canvasSize.y - pad * 2.0f;
        return ImVec2(
            canvasPos.x + pad + core::ClampFloat(densityX, 0.0f, 1.0f) * w,
            canvasPos.y + pad + (1.0f - core::ClampFloat(altitudeY, 0.0f, 1.0f)) * h);
    };

    auto fromScreen = [&](const ImVec2& pt) -> model::ProfileControlPoint {
        const float pad = 8.0f;
        const float w = std::max(canvasSize.x - pad * 2.0f, 1.0f);
        const float h = std::max(canvasSize.y - pad * 2.0f, 1.0f);
        model::ProfileControlPoint out;
        out.density = core::ClampFloat((pt.x - (canvasPos.x + pad)) / w, 0.0f, 1.0f);
        out.altitude = core::ClampFloat(1.0f - (pt.y - (canvasPos.y + pad)) / h, 0.0f, 1.0f);
        return out;
    };

    // Altitude zoning bands by cloud genus
    if (params.showAltitudeGuides) {
        struct ZoneBand {
            float minY;
            float maxY;
            ImU32 color;
            const char* label;
        };
        const ZoneBand zones[] = {
            {0.10f, 0.96f, IM_COL32(138, 82, 190, 34), "Cumulonimbus (Tower/Anvil)"},
            {0.12f, 0.68f, IM_COL32(215, 152, 58, 42), "Cumulus"},
            {0.15f, 0.42f, IM_COL32(62, 168, 162, 44), "Stratocumulus"},
            {0.04f, 0.24f, IM_COL32(82, 132, 205, 52), "Stratus"}
        };
        for (const auto& z : zones) {
            const ImVec2 pTopLeft = toScreen(0.0f, z.maxY);
            const ImVec2 pBotRight = toScreen(1.0f, z.minY);
            drawList->AddRectFilled(pTopLeft, pBotRight, z.color);
            drawList->AddText(ImVec2(pTopLeft.x + 4.0f, pTopLeft.y + 2.0f), IM_COL32(210, 220, 235, 165), z.label);
        }
    }

    // Grid lines + altitude labels in meters
    for (int i = 0; i <= 4; ++i) {
        const float t = static_cast<float>(i) * 0.25f;
        const ImVec2 h0 = toScreen(0.0f, t);
        const ImVec2 h1 = toScreen(1.0f, t);
        drawList->AddLine(h0, h1, IM_COL32(255, 255, 255, 28));

        const ImVec2 v0 = toScreen(t, 0.0f);
        const ImVec2 v1 = toScreen(t, 1.0f);
        drawList->AddLine(v0, v1, IM_COL32(255, 255, 255, 24));

        const float meters = params.baseAltitudeMeters + t * params.layerThicknessMeters;
        char altLabel[32] = {};
        std::snprintf(altLabel, sizeof(altLabel), "%.0fm", meters);
        drawList->AddText(ImVec2(h1.x - 46.0f, h0.y - 13.0f), IM_COL32(180, 195, 210, 160), altLabel);
    }

    // Filled density silhouette + smooth curve
    constexpr int kSamples = 64;
    for (int i = 0; i < kSamples; ++i) {
        const float y0 = static_cast<float>(i) / static_cast<float>(kSamples);
        const float y1 = static_cast<float>(i + 1) / static_cast<float>(kSamples);
        const float d0 = model::VerticalProfileCurve::EvaluateDensity(params.controlPoints, y0);
        const float d1 = model::VerticalProfileCurve::EvaluateDensity(params.controlPoints, y1);

        const ImVec2 left0 = toScreen(0.0f, y0);
        const ImVec2 left1 = toScreen(0.0f, y1);
        const ImVec2 c0 = toScreen(d0, y0);
        const ImVec2 c1 = toScreen(d1, y1);

        drawList->AddQuadFilled(left1, c1, c0, left0, IM_COL32(92, 185, 255, 58));
        drawList->AddLine(c0, c1, IM_COL32(115, 210, 255, 255), 2.2f);
    }

    // Mouse interaction with control points
    int hoveredPoint = -1;
    const float pickRadiusSq = 9.0f * 9.0f;
    for (size_t i = 0; i < params.controlPoints.size(); ++i) {
        const ImVec2 sp = toScreen(params.controlPoints[i].density, params.controlPoints[i].altitude);
        const float dx = io.MousePos.x - sp.x;
        const float dy = io.MousePos.y - sp.y;
        if (dx * dx + dy * dy <= pickRadiusSq) {
            hoveredPoint = static_cast<int>(i);
            break;
        }
    }

    if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        m_activePointIndex = hoveredPoint;
        if (hoveredPoint < 0 && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) && params.controlPoints.size() < 16) {
            model::ProfileControlPoint added = fromScreen(io.MousePos);
            params.controlPoints.push_back(added);
            std::sort(
                params.controlPoints.begin(),
                params.controlPoints.end(),
                [](const model::ProfileControlPoint& a, const model::ProfileControlPoint& b) { return a.altitude < b.altitude; });
            changed = true;
        }
    }

    if (hovered && hoveredPoint > 0 && hoveredPoint + 1 < static_cast<int>(params.controlPoints.size()) &&
        ImGui::IsMouseClicked(ImGuiMouseButton_Right) && params.controlPoints.size() > 3) {
        params.controlPoints.erase(params.controlPoints.begin() + hoveredPoint);
        m_activePointIndex = -1;
        changed = true;
    }

    if (m_activePointIndex >= 0 && m_activePointIndex < static_cast<int>(params.controlPoints.size())) {
        if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            model::ProfileControlPoint dragged = fromScreen(io.MousePos);
            if (m_activePointIndex == 0) {
                dragged.altitude = 0.0f;
            } else if (m_activePointIndex + 1 == static_cast<int>(params.controlPoints.size())) {
                dragged.altitude = 1.0f;
            } else {
                const float lo = params.controlPoints[m_activePointIndex - 1].altitude + 0.015f;
                const float hi = params.controlPoints[m_activePointIndex + 1].altitude - 0.015f;
                dragged.altitude = core::ClampFloat(dragged.altitude, lo, hi);
            }
            params.controlPoints[m_activePointIndex] = dragged;
            changed = true;
        } else {
            m_activePointIndex = -1;
        }
    }

    // Draw control points
    for (size_t i = 0; i < params.controlPoints.size(); ++i) {
        const ImVec2 sp = toScreen(params.controlPoints[i].density, params.controlPoints[i].altitude);
        const bool isSelected = (static_cast<int>(i) == m_activePointIndex || static_cast<int>(i) == hoveredPoint);
        drawList->AddCircleFilled(sp, isSelected ? 6.0f : 4.5f, isSelected ? IM_COL32(255, 215, 80, 255) : IM_COL32(240, 248, 255, 245));
        drawList->AddCircle(sp, isSelected ? 6.5f : 5.0f, IM_COL32(15, 20, 28, 255), 0, 1.5f);
    }

    drawList->AddRect(canvasPos, canvasMax, IM_COL32(75, 88, 108, 220), 4.0f);
    drawList->AddText(ImVec2(canvasPos.x + 8.0f, canvasMax.y - 18.0f), IM_COL32(165, 180, 200, 185), "X: Density [0..1]  |  Y: Altitude");

    return changed;
}

} // namespace caelum::ui
