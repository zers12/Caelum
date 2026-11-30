#pragma once

#include "ui/AuthoringUiContext.h"
#include "ui/widgets/VerticalProfileCurveWidget.h"

namespace caelum::ui {

class VerticalProfilePanel {
public:
    void Draw(AuthoringUiContext& ctx, float timeSeconds);

private:
    VerticalProfileCurveWidget m_curveWidget;
};

} // namespace caelum::ui
