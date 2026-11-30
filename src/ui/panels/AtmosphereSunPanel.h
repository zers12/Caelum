#pragma once

#include "ui/AuthoringUiContext.h"

namespace caelum::ui {

class AtmosphereSunPanel {
public:
    void Draw(AuthoringUiContext& ctx, float timeSeconds);
};

} // namespace caelum::ui
