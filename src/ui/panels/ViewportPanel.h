#pragma once

#include "ui/AuthoringUiContext.h"

namespace caelum::ui {

class ViewportPanel {
public:
    void Draw(AuthoringUiContext& ctx);

private:
    void DrawViewportControlsOverlay(AuthoringUiContext& ctx, const ImVec2& viewportMin, const ImVec2& viewportMax);
    void DrawTutorialOverlay(AuthoringUiContext& ctx, const ImVec2& viewportMin);
};

} // namespace caelum::ui
