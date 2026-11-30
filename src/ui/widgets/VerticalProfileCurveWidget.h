#pragma once

#include "model/CloudAuthoringParams.h"

namespace caelum::ui {

class VerticalProfileCurveWidget {
public:
    // Draws interactive spline curve editor (X = Density [0..1], Y = Normalized Altitude [0..1]).
    // Returns true if control points were modified.
    bool Draw(const char* id, model::VerticalProfileParams& params, float canvasHeight = 210.0f);

private:
    int m_activePointIndex = -1;
};

} // namespace caelum::ui
