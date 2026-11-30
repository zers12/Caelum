#include "ui/panels/ViewportPanel.h"
#include "ui/DockLayoutBuilder.h"
#include <imgui.h>
#include <algorithm>

namespace caelum::ui {

void ViewportPanel::Draw(AuthoringUiContext& ctx) {
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    const bool open = ImGui::Begin(DockLayoutBuilder::kPanelViewport);
    ImGui::PopStyleVar();

    if (open) {
        const ImVec2 avail = ImGui::GetContentRegionAvail();
        const uint32_t targetW = static_cast<uint32_t>(std::max(avail.x, 64.0f));
        const uint32_t targetH = static_cast<uint32_t>(std::max(avail.y, 64.0f));
        ctx.actions.desiredViewportWidth = targetW;
        ctx.actions.desiredViewportHeight = targetH;

        const ImVec2 vpMin = ImGui::GetCursorScreenPos();
        const ImVec2 vpMax(vpMin.x + avail.x, vpMin.y + avail.y);

        if (ctx.viewportTexture.IsValid() && avail.x > 1.0f && avail.y > 1.0f) {
            ImGui::Image(ctx.viewportTexture.ToImTextureId(), avail);
        } else {
            ImGui::Dummy(avail);
        }

        const bool imageHovered = ImGui::IsItemHovered();
        const ImGuiIO& io = ImGui::GetIO();

        model::ViewportInputState& vin = ctx.actions.viewportInput;
        vin.hovered = imageHovered;
        vin.rightMouseDown = ImGui::IsMouseDown(ImGuiMouseButton_Right);
        vin.leftMouseDown = ImGui::IsMouseDown(ImGuiMouseButton_Left);
        vin.middleMouseDown = ImGui::IsMouseDown(ImGuiMouseButton_Middle);
        vin.altDown = io.KeyAlt;
        vin.shiftDown = io.KeyShift;
        vin.mouseDelta = core::Float2{io.MouseDelta.x, io.MouseDelta.y};
        vin.mouseWheel = imageHovered ? io.MouseWheel : 0.0f;

        vin.moveForward = 0.0f;
        vin.moveRight = 0.0f;
        vin.moveUp = 0.0f;
        if ((imageHovered || vin.rightMouseDown) && !io.WantTextInput) {
            if (ImGui::IsKeyDown(ImGuiKey_W)) vin.moveForward += 1.0f;
            if (ImGui::IsKeyDown(ImGuiKey_S)) vin.moveForward -= 1.0f;
            if (ImGui::IsKeyDown(ImGuiKey_D)) vin.moveRight += 1.0f;
            if (ImGui::IsKeyDown(ImGuiKey_A)) vin.moveRight -= 1.0f;
            if (ImGui::IsKeyDown(ImGuiKey_E) || ImGui::IsKeyDown(ImGuiKey_Space)) vin.moveUp += 1.0f;
            if (ImGui::IsKeyDown(ImGuiKey_Q) || ImGui::IsKeyDown(ImGuiKey_C)) vin.moveUp -= 1.0f;
        }

        DrawViewportControlsOverlay(ctx, vpMin, vpMax);
        DrawTutorialOverlay(ctx, vpMin);
    }
    ImGui::End();
}

void ViewportPanel::DrawViewportControlsOverlay(
    AuthoringUiContext& ctx,
    const ImVec2& viewportMin,
    const ImVec2& viewportMax) {
    ImGui::SetNextWindowPos(ImVec2(viewportMax.x - 14.0f, viewportMin.y + 12.0f), ImGuiCond_Always, ImVec2(1.0f, 0.0f));
    const ImGuiWindowFlags flags =
        ImGuiWindowFlags_NoBackground |
        ImGuiWindowFlags_NoTitleBar |
        ImGuiWindowFlags_AlwaysAutoResize |
        ImGuiWindowFlags_NoSavedSettings |
        ImGuiWindowFlags_NoFocusOnAppearing |
        ImGuiWindowFlags_NoNav |
        ImGuiWindowFlags_NoDocking;

    if (ImGui::Begin("##ViewportControlsOverlay", nullptr, flags)) {
        const bool isSingle = ctx.sandbox->IsSingleCloudMode();

        // Semi-transparent pill backdrop for readability over bright clouds
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const ImVec2 wMin = ImGui::GetWindowPos();
        const ImVec2 wMax(wMin.x + ImGui::GetWindowSize().x, wMin.y + ImGui::GetWindowSize().y);
        dl->AddRectFilled(wMin, wMax, IM_COL32(14, 18, 25, 185), 6.0f);
        dl->AddRect(wMin, wMax, IM_COL32(90, 110, 140, 160), 6.0f);

        if (!isSingle) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.20f, 0.50f, 0.78f, 0.95f));
        } else {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.20f, 0.24f, 0.30f, 0.85f));
        }
        if (ImGui::Button("Normal (Cloudscape)") && isSingle) {
            ctx.sandbox->Discard();
        }
        ImGui::PopStyleColor();

        ImGui::SameLine();

        if (isSingle) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.76f, 0.48f, 0.14f, 0.95f));
        } else {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.20f, 0.24f, 0.30f, 0.85f));
        }
        if (ImGui::Button("Single Cloud (Sandbox)") && !isSingle) {
            ctx.sandbox->EnterSingleCloudMode();
        }
        ImGui::PopStyleColor();

        if (isSingle) {
            ImGui::Spacing();
            ImGui::TextColored(ImVec4(1.0f, 0.82f, 0.36f, 1.0f), "Working Copy Active (Alt+LMB / RMB Orbit)");
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.18f, 0.58f, 0.32f, 0.95f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.24f, 0.70f, 0.40f, 1.0f));
            if (ImGui::Button("Apply to Scene", ImVec2(138.0f, 0.0f))) {
                ctx.sandbox->ApplyToScene();
                ctx.actions.verticalProfileChanged = true;
                ctx.actions.atmosphereChanged = true;
            }
            ImGui::PopStyleColor(2);

            ImGui::SameLine();
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.62f, 0.22f, 0.22f, 0.95f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.76f, 0.28f, 0.28f, 1.0f));
            if (ImGui::Button("Discard", ImVec2(100.0f, 0.0f))) {
                ctx.sandbox->Discard();
                ctx.actions.verticalProfileChanged = true;
                ctx.actions.atmosphereChanged = true;
            }
            ImGui::PopStyleColor(2);
        }
    }
    ImGui::End();
}

void ViewportPanel::DrawTutorialOverlay(AuthoringUiContext& ctx, const ImVec2& viewportMin) {
    if (!ctx.tutorial->IsActive()) {
        return;
    }

    ImGui::SetNextWindowPos(ImVec2(viewportMin.x + 14.0f, viewportMin.y + 12.0f), ImGuiCond_Always);
    ImGui::SetNextWindowSizeConstraints(ImVec2(310.0f, 0.0f), ImVec2(390.0f, 260.0f));
    ImGui::SetNextWindowBgAlpha(0.84f);

    const ImGuiWindowFlags flags =
        ImGuiWindowFlags_AlwaysAutoResize |
        ImGuiWindowFlags_NoSavedSettings |
        ImGuiWindowFlags_NoFocusOnAppearing |
        ImGuiWindowFlags_NoNav |
        ImGuiWindowFlags_NoDocking;

    if (ImGui::Begin("Interactive Tutorial", nullptr, flags)) {
        ImGui::TextColored(ImVec4(0.98f, 0.80f, 0.28f, 1.0f), "%s", ctx.tutorial->GetStepTitle());
        ImGui::Separator();
        ImGui::PushTextWrapPos(ImGui::GetCursorPos().x + 350.0f);
        ImGui::TextUnformatted(ctx.tutorial->GetStepInstruction());
        ImGui::PopTextWrapPos();
        ImGui::Spacing();

        const bool canNext = ctx.tutorial->CanAdvanceStep();
        ImGui::BeginDisabled(!canNext);
        if (ImGui::Button("Next Step", ImVec2(110.0f, 0.0f))) {
            ctx.tutorial->AdvanceStep();
        }
        ImGui::EndDisabled();

        ImGui::SameLine();
        if (ImGui::Button("Skip Step")) {
            ctx.tutorial->AdvanceStep();
        }
        ImGui::SameLine();
        if (ImGui::Button("Close Tutorial")) {
            ctx.tutorial->Close();
        }
    }
    ImGui::End();
}

} // namespace caelum::ui
