#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace caelum::model {

enum class BaseCloudType : int {
    Stratus = 0,
    Stratocumulus = 1,
    Cumulus = 2,
    Cumulonimbus = 3
};

enum class WeatherChannel : int {
    Coverage = 0,
    Type = 1,
    DensityScale = 2,
    CompositeRgb = 3
};

enum class TimeOfDayPreset : int {
    Custom = 0,
    Morning = 1,
    Noon = 2,
    Sunset = 3
};

enum class TonemapMethod : int {
    GtTonemap = 0,
    AcesFitted = 1,
    LinearNone = 2
};

enum class RaymarchResolutionScale : int {
    Full = 0,
    Half = 1,
    Quarter = 2
};

struct GenerativeParams {
    BaseCloudType baseCloudType = BaseCloudType::Cumulus;
    float coverage = 0.52f;
    float baseFrequency = 3.5f;
    float typeVariation = 0.30f;
    float densityScaleBase = 0.82f;
    uint32_t seed = 1337u;
};

struct WeatherBrushParams {
    WeatherChannel activeChannel = WeatherChannel::Coverage;
    float brushRadius = 0.085f;
    float brushFalloff = 0.65f;
    float brushStrength = 0.45f;
    float targetValue = 0.85f;
    bool eraseMode = false;
    float jitterStrength = 0.35f;
    float jitterFrequency = 14.0f;
};

struct ProfileControlPoint {
    float altitude = 0.0f; // Normalized height [0, 1] (Vertical axis)
    float density = 0.0f;  // Normalized density probability [0, 1] (Horizontal axis)
};

struct VerticalProfileParams {
    std::vector<ProfileControlPoint> controlPoints = {
        {0.00f, 0.00f},
        {0.10f, 0.92f},
        {0.35f, 0.86f},
        {0.62f, 0.42f},
        {0.82f, 0.00f},
        {1.00f, 0.00f}
    };
    float baseAltitudeMeters = 1500.0f;
    float layerThicknessMeters = 3000.0f;
    float worldExtentKm = 64.0f;
    float windDirectionDeg = 35.0f;
    float windSpeedMps = 16.0f;
    float windSkewMeters = 420.0f;
    float anvilBias = 0.18f;
    bool showAltitudeGuides = true;
};

struct CloudLightingParams {
    float extinctionScale = 0.045f;
    float powderStrength = 0.85f;
    float hgForwardG = 0.68f;
    float hgBackwardG = -0.28f;
    float phaseBlend = 0.65f;
    float multipleScatteringStrength = 0.80f;
    float ambientStrength = 0.52f;
    float detailErosionStrength = 0.36f;
    float baseNoiseScale = 0.00028f;
    float detailNoiseScale = 0.0022f;
    bool animateWind = true;
};

struct RaymarchQualityParams {
    RaymarchResolutionScale resolutionScale = RaymarchResolutionScale::Full;
    float nearStepMeters = 22.0f;
    float farStepOffsetMeters = 96.0f;
    int maxSteps = 160;
    int lightMarchSteps = 6;
    bool enableBayerDither = false;
    bool enableBlueNoiseJitter = true;
    bool enableTemporalBlend = true;
    float temporalBlendAlpha = 0.14f;
};

struct AtmosphereSunParams {
    TimeOfDayPreset preset = TimeOfDayPreset::Morning;
    float sunZenithDeg = 64.0f;
    float sunAzimuthDeg = 42.0f;
    float sunDiskAngularRadiusDeg = 0.56f;
    float sunIlluminance = 24.0f;
    float mieTurbidity = 1.25f;
    float groundAlbedo = 0.20f;
};

struct PostProcessParams {
    float bloomThreshold = 1.80f;
    float bloomIntensity = 0.14f;
    float exposureEv = -2.55f;
    TonemapMethod tonemapMethod = TonemapMethod::GtTonemap;
};

struct BakeExportParams {
    int resolutionX = 512;
    int resolutionY = 512;
    int resolutionZ = 64;
    bool clipEmptyBounds = true;
    bool exportDdsSidecar = true;
    std::string outputName = "cloudscape_authored";
};

struct CloudDocumentState {
    GenerativeParams generative;
    WeatherBrushParams brush;
    VerticalProfileParams verticalProfile;
    CloudLightingParams lighting;
    RaymarchQualityParams quality;
    AtmosphereSunParams atmosphere;
    PostProcessParams postProcess;
    BakeExportParams bakeExport;
};

} // namespace caelum::model
