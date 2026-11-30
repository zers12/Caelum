#pragma once

#include "ui/AuthoringUiContext.h"

namespace caelum::ui {

class PostProcessPanel {
public:
    void Draw(AuthoringUiContext& ctx, float timeSeconds);
};

} // namespace caelum::ui
