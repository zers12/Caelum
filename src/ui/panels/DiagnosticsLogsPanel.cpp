#include "ui/panels/DiagnosticsLogsPanel.h"
#include "ui/DockLayoutBuilder.h"
#include <imgui.h>

namespace caelum::ui {

void DiagnosticsLogsPanel::Draw(AuthoringUiContext& ctx, float timeSeconds) {
    const int pushed = ctx.tutorial->PushHighlightStyleIfNeeded(TutorialTarget::DiagnosticsExport, timeSeconds);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, pushed > 0 ? 2.0f : 1.0f);

    if (ImGui::Begin(DockLayoutBuilder::kPanelDiagnostics)) {
        const float exportZoneWidth = 330.0f;
        const float leftChildWidth = ImGui::GetContentRegionAvail().x - exportZoneWidth - 12.0f;

        if (ImGui::BeginChild("##DiagTabsRegion", ImVec2(leftChildWidth > 120.0f ? leftChildWidth : 120.0f, 0.0f), false)) {
            if (ImGui::BeginTabBar("##DiagTabBar")) {
                if (ImGui::BeginTabItem("Log")) {
                    if (ImGui::SmallButton("Clear")) {
                        ctx.logBuffer->Clear();
                    }
                    ImGui::SameLine();
                    if (ImGui::SmallButton("Reload Shaders (F5)")) {
                        ctx.actions.requestReloadShaders = true;
                    }
                    ImGui::Separator();

                    if (ImGui::BeginChild("##LogScroll", ImVec2(0.0f, 0.0f), false, ImGuiWindowFlags_HorizontalScrollbar)) {
                        for (const auto& entry : ctx.logBuffer->GetEntries()) {
                            ImVec4 col(0.82f, 0.86f, 0.92f, 1.0f);
                            if (entry.severity == core::LogSeverity::Warning) {
                                col = ImVec4(0.96f, 0.78f, 0.28f, 1.0f);
                            } else if (entry.severity == core::LogSeverity::Error) {
                                col = ImVec4(0.98f, 0.38f, 0.38f, 1.0f);
                            }
                            ImGui::TextColored(col, "[%s][%s] %s", entry.timestamp.c_str(), entry.category.c_str(), entry.message.c_str());
                        }
                        if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY()) {
                            ImGui::SetScrollHereY(1.0f);
                        }
                    }
                    ImGui::EndChild();
                    ImGui::EndTabItem();
                }

                if (ImGui::BeginTabItem("Profiler")) {
                    ImGui::Text(
                        "GPU: %s  |  Viewport: %u x %u  |  Raymarch: %u x %u  |  Total GPU: %.2f ms (%.1f FPS)",
                        ctx.adapterNameUtf8.c_str(),
                        ctx.renderWidth,
                        ctx.renderHeight,
                        ctx.raymarchWidth,
                        ctx.raymarchHeight,
                        ctx.totalGpuMs,
                        ImGui::GetIO().Framerate);
                    ImGui::Separator();

                    if (ImGui::BeginTable("##GpuTimingsTable", 3, ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
                        ImGui::TableSetupColumn("Pass", ImGuiTableColumnFlags_WidthFixed, 200.0f);
                        ImGui::TableSetupColumn("GPU Time", ImGuiTableColumnFlags_WidthFixed, 90.0f);
                        ImGui::TableSetupColumn("Budget Share", ImGuiTableColumnFlags_WidthStretch);
                        ImGui::TableHeadersRow();

                        for (const auto& p : ctx.passTimings) {
                            ImGui::TableNextRow();
                            ImGui::TableSetColumnIndex(0);
                            ImGui::TextUnformatted(p.name.c_str());
                            ImGui::TableSetColumnIndex(1);
                            ImGui::Text("%.3f ms", p.milliseconds);
                            ImGui::TableSetColumnIndex(2);
                            const float frac = p.milliseconds / 4.0f; // 4ms reference budget bar
                            ImGui::ProgressBar(frac > 1.0f ? 1.0f : frac, ImVec2(-1.0f, 13.0f), "");
                        }
                        ImGui::EndTable();
                    }
                    ImGui::EndTabItem();
                }
                ImGui::EndTabBar();
            }
        }
        ImGui::EndChild();

        ImGui::SameLine();

        if (ImGui::BeginChild("##ExportBakeRegion", ImVec2(0.0f, 0.0f), true)) {
            model::BakeExportParams& bake = ctx.sandbox->MutableActiveState().bakeExport;
            ImGui::TextUnformatted("Caelum Cloud Volume (.cvol)");
            ImGui::TextDisabled("%d x %d x %d  |  R:Profile G:Type B:Scale", bake.resolutionX, bake.resolutionY, bake.resolutionZ);
            ImGui::Checkbox("Clip Empty AABB", &bake.clipEmptyBounds);
            ImGui::SameLine();
            ImGui::Checkbox("3D DDS", &bake.exportDdsSidecar);

            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.16f, 0.54f, 0.38f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.22f, 0.68f, 0.48f, 1.0f));
            if (ImGui::Button("Export Cloud Volume", ImVec2(-1.0f, 28.0f))) {
                ctx.actions.requestBakeVolume = true;
                ctx.tutorial->NotifyTargetInteracted(TutorialTarget::DiagnosticsExport);
            }
            ImGui::PopStyleColor(2);
        }
        ImGui::EndChild();
    }
    ImGui::End();

    ImGui::PopStyleVar();
    TutorialController::PopHighlightStyle(pushed);
}

} // namespace caelum::ui
