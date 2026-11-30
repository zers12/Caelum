#pragma once

#include "model/CloudAuthoringParams.h"
#include <cstdint>

namespace caelum::model {

enum class CloudPresetId : uint8_t {
    ScatteredCumulus = 0,
    OvercastStratocumulus,
    CalmStratus,
    StormCumulonimbus
};

class CloudPresetLibrary {
public:
    static void ApplyCloudPreset(CloudPresetId preset, CloudDocumentState& state);
    static void ApplyBaseTypeProfile(BaseCloudType cloudType, VerticalProfileParams& profile);
    static void ApplyTimeOfDayPreset(TimeOfDayPreset preset, AtmosphereSunParams& atmos, PostProcessParams& post);
    static const char* GetCloudPresetName(CloudPresetId preset);
};

} // namespace caelum::model
