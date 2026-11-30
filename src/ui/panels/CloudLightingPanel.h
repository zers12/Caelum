#pragma once

#include "ui/AuthoringUiContext.h"

namespace caelum::ui {

class CloudLightingPanel {
public:
    void Draw(AuthoringUiContext& ctx, float timeSeconds);
};

} // namespace caelum::ui
