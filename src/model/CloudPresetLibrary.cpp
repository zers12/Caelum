#include "model/CloudPresetLibrary.h"

namespace caelum::model {

void CloudPresetLibrary::ApplyBaseTypeProfile(BaseCloudType cloudType, VerticalProfileParams& profile) {
    switch (cloudType) {
    case BaseCloudType::Stratus:
        profile.controlPoints = {
            {0.00f, 0.00f},
            {0.06f, 0.88f},
            {0.18f, 0.90f},
            {0.26f, 0.25f},
            {0.34f, 0.00f},
            {1.00f, 0.00f}
        };
        profile.anvilBias = 0.0f;
        break;
    case BaseCloudType::Stratocumulus:
        profile.controlPoints = {
            {0.00f, 0.00f},
            {0.12f, 0.92f},
            {0.28f, 0.95f},
            {0.42f, 0.35f},
            {0.52f, 0.00f},
            {1.00f, 0.00f}
        };
        profile.anvilBias = 0.05f;
        break;
    case BaseCloudType::Cumulus:
        profile.controlPoints = {
            {0.00f, 0.00f},
            {0.10f, 0.94f},
            {0.35f, 0.88f},
            {0.62f, 0.44f},
            {0.78f, 0.00f},
            {1.00f, 0.00f}
        };
        profile.anvilBias = 0.16f;
        break;
    case BaseCloudType::Cumulonimbus:
        profile.controlPoints = {
            {0.00f, 0.00f},
            {0.08f, 0.96f},
            {0.45f, 0.84f},
            {0.78f, 0.92f},
            {0.94f, 0.55f},
            {1.00f, 0.00f}
        };
        profile.anvilBias = 0.65f;
        break;
    }
}

void CloudPresetLibrary::ApplyCloudPreset(CloudPresetId preset, CloudDocumentState& state) {
    switch (preset) {
    case CloudPresetId::ScatteredCumulus:
        state.generative.baseCloudType = BaseCloudType::Cumulus;
        state.generative.coverage = 0.50f;
        state.generative.baseFrequency = 3.6f;
        state.generative.typeVariation = 0.28f;
        state.generative.densityScaleBase = 0.84f;
        state.verticalProfile.baseAltitudeMeters = 1500.0f;
        state.verticalProfile.layerThicknessMeters = 3000.0f;
        state.verticalProfile.windSkewMeters = 420.0f;
        state.lighting.extinctionScale = 0.046f;
        state.lighting.powderStrength = 0.85f;
        ApplyBaseTypeProfile(BaseCloudType::Cumulus, state.verticalProfile);
        break;

    case CloudPresetId::OvercastStratocumulus:
        state.generative.baseCloudType = BaseCloudType::Stratocumulus;
        state.generative.coverage = 0.82f;
        state.generative.baseFrequency = 2.8f;
        state.generative.typeVariation = 0.20f;
        state.generative.densityScaleBase = 0.92f;
        state.verticalProfile.baseAltitudeMeters = 1200.0f;
        state.verticalProfile.layerThicknessMeters = 2200.0f;
        state.verticalProfile.windSkewMeters = 260.0f;
        state.lighting.extinctionScale = 0.055f;
        state.lighting.powderStrength = 0.72f;
        ApplyBaseTypeProfile(BaseCloudType::Stratocumulus, state.verticalProfile);
        break;

    case CloudPresetId::CalmStratus:
        state.generative.baseCloudType = BaseCloudType::Stratus;
        state.generative.coverage = 0.64f;
        state.generative.baseFrequency = 2.1f;
        state.generative.typeVariation = 0.12f;
        state.generative.densityScaleBase = 0.58f;
        state.verticalProfile.baseAltitudeMeters = 900.0f;
        state.verticalProfile.layerThicknessMeters = 1800.0f;
        state.verticalProfile.windSkewMeters = 180.0f;
        state.lighting.extinctionScale = 0.032f;
        state.lighting.powderStrength = 0.55f;
        ApplyBaseTypeProfile(BaseCloudType::Stratus, state.verticalProfile);
        break;

    case CloudPresetId::StormCumulonimbus:
        state.generative.baseCloudType = BaseCloudType::Cumulonimbus;
        state.generative.coverage = 0.72f;
        state.generative.baseFrequency = 3.0f;
        state.generative.typeVariation = 0.42f;
        state.generative.densityScaleBase = 0.96f;
        state.verticalProfile.baseAltitudeMeters = 1100.0f;
        state.verticalProfile.layerThicknessMeters = 5200.0f;
        state.verticalProfile.windSkewMeters = 750.0f;
        state.lighting.extinctionScale = 0.068f;
        state.lighting.powderStrength = 0.95f;
        ApplyBaseTypeProfile(BaseCloudType::Cumulonimbus, state.verticalProfile);
        break;
    }
}

void CloudPresetLibrary::ApplyTimeOfDayPreset(
    TimeOfDayPreset preset,
    AtmosphereSunParams& atmos,
    PostProcessParams& post) {
    atmos.preset = preset;
    switch (preset) {
    case TimeOfDayPreset::Morning:
        atmos.sunZenithDeg = 66.0f;
        atmos.sunAzimuthDeg = 42.0f;
        atmos.sunIlluminance = 24.0f;
        atmos.mieTurbidity = 1.30f;
        post.exposureEv = -2.55f;
        break;
    case TimeOfDayPreset::Noon:
        atmos.sunZenithDeg = 24.0f;
        atmos.sunAzimuthDeg = 75.0f;
        atmos.sunIlluminance = 28.0f;
        atmos.mieTurbidity = 1.05f;
        post.exposureEv = -3.05f;
        break;
    case TimeOfDayPreset::Sunset:
        atmos.sunZenithDeg = 85.2f;
        atmos.sunAzimuthDeg = 78.0f;
        atmos.sunIlluminance = 26.0f;
        atmos.mieTurbidity = 1.75f;
        post.exposureEv = -1.75f;
        break;
    case TimeOfDayPreset::Custom:
        break;
    }
}

const char* CloudPresetLibrary::GetCloudPresetName(CloudPresetId preset) {
    switch (preset) {
    case CloudPresetId::ScatteredCumulus:
        return "Scattered";
    case CloudPresetId::OvercastStratocumulus:
        return "Overcast";
    case CloudPresetId::CalmStratus:
        return "Stratus";
    case CloudPresetId::StormCumulonimbus:
        return "Storm";
    }
    return "Preset";
}

} // namespace caelum::model
