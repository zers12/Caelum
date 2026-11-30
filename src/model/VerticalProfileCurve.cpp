#include "model/VerticalProfileCurve.h"
#include "core/MathTypes.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace caelum::model {

float VerticalProfileCurve::EvaluateDensity(
    const std::vector<ProfileControlPoint>& points,
    float normalizedAltitude) {
    if (points.empty()) {
        return 0.0f;
    }

    const float h = core::ClampFloat(normalizedAltitude, 0.0f, 1.0f);
    const size_t n = points.size();
    if (n == 1 || h <= points.front().altitude) {
        return core::ClampFloat(points.front().density, 0.0f, 1.0f);
    }
    if (h >= points.back().altitude) {
        return core::ClampFloat(points.back().density, 0.0f, 1.0f);
    }

    // Compute secant slopes per interval
    std::vector<float> dx(n - 1, 0.0f);
    std::vector<float> delta(n - 1, 0.0f);
    for (size_t i = 0; i + 1 < n; ++i) {
        dx[i] = std::max(points[i + 1].altitude - points[i].altitude, 1e-5f);
        delta[i] = (points[i + 1].density - points[i].density) / dx[i];
    }

    // Initial tangents with monotonicity-preserving sign check
    std::vector<float> tangents(n, 0.0f);
    tangents[0] = delta[0];
    tangents[n - 1] = delta[n - 2];
    for (size_t i = 1; i + 1 < n; ++i) {
        if (delta[i - 1] * delta[i] <= 0.0f) {
            tangents[i] = 0.0f;
        } else {
            // Weighted harmonic mean (Fritsch-Butland / PCHIP)
            const float w1 = 2.0f * dx[i] + dx[i - 1];
            const float w2 = dx[i] + 2.0f * dx[i - 1];
            tangents[i] = (w1 + w2) / (w1 / delta[i - 1] + w2 / delta[i]);
        }
    }

    // Fritsch-Carlson overshoot clamping: alpha^2 + beta^2 <= 9
    for (size_t i = 0; i + 1 < n; ++i) {
        if (std::abs(delta[i]) < 1e-6f) {
            tangents[i] = 0.0f;
            tangents[i + 1] = 0.0f;
        } else {
            const float alpha = tangents[i] / delta[i];
            const float beta = tangents[i + 1] / delta[i];
            const float sqSum = alpha * alpha + beta * beta;
            if (sqSum > 9.0f) {
                const float tau = 3.0f / std::sqrt(sqSum);
                tangents[i] = tau * alpha * delta[i];
                tangents[i + 1] = tau * beta * delta[i];
            }
        }
    }

    size_t seg = 0;
    for (size_t i = 0; i + 1 < n; ++i) {
        if (h >= points[i].altitude && h <= points[i + 1].altitude) {
            seg = i;
            break;
        }
    }

    const float span = dx[seg];
    const float t = core::ClampFloat((h - points[seg].altitude) / span, 0.0f, 1.0f);
    const float t2 = t * t;
    const float t3 = t2 * t;

    const float h00 = 2.0f * t3 - 3.0f * t2 + 1.0f;
    const float h10 = t3 - 2.0f * t2 + t;
    const float h01 = -2.0f * t3 + 3.0f * t2;
    const float h11 = t3 - t2;

    const float val = h00 * points[seg].density +
                      h10 * (span * tangents[seg]) +
                      h01 * points[seg + 1].density +
                      h11 * (span * tangents[seg + 1]);
    return core::ClampFloat(val, 0.0f, 1.0f);
}

} // namespace caelum::model
