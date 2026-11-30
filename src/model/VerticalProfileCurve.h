#pragma once

#include "model/CloudAuthoringParams.h"
#include <vector>

namespace caelum::model {

class VerticalProfileCurve {
public:
    // Evaluates cloud density [0..1] at normalized altitude [0..1] using
    // Fritsch-Carlson monotonic piecewise cubic Hermite interpolation (PCHIP).
    static float EvaluateDensity(const std::vector<ProfileControlPoint>& points, float normalizedAltitude);
};

} // namespace caelum::model
