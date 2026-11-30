#pragma once

#include "ui/AuthoringUiContext.h"

namespace caelum::ui {

class DiagnosticsLogsPanel {
public:
    void Draw(AuthoringUiContext& ctx, float timeSeconds);
};

} // namespace caelum::ui
