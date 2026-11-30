#include "NoiseLib.hlsli"

cbuffer WeatherGenConstants : register(b0) {
    uint2 gMapSize;
    uint  gSeed;
    uint  gBaseCloudType;
    float gCoverage;
    float gBaseFrequency;
    float gTypeVariation;
    float gDensityScaleBase;
};

RWTexture2D<float4> gWeatherMapOut : register(u0);

[numthreads(8, 8, 1)]
void CSGenerateWeather(uint3 dtid : SV_DispatchThreadID) {
    if (dtid.x >= gMapSize.x || dtid.y >= gMapSize.y) {
        return;
    }

    float2 uv = (float2(dtid.xy) + 0.5f) / float2(gMapSize);
    int basePeriod = max(int(round(gBaseFrequency)), 1);

    // Air-mass macro overlap + higher-frequency vapor emission footprints
    float macroAirMass = TileableFbm2D(uv, max(basePeriod, 2), 4, gSeed);
    float footprint    = TileableFbm2D(uv + float2(0.37f, 0.19f), basePeriod * 2, 4, gSeed + 73u);
    float rawSignal    = SaturateRemap(macroAirMass * 0.60f + footprint * 0.40f, 0.27f, 0.75f, 0.0f, 1.0f);

    // Remap by artist coverage slider so clouds inflate/contract organically with strong cumulus cores
    float lowCut = lerp(0.88f, 0.05f, saturate(gCoverage));
    float highCut = lerp(1.00f, 0.58f, saturate(gCoverage));
    float coverageOut = SaturateRemap(rawSignal, lowCut, max(highCut, lowCut + 0.08f), 0.0f, 1.0f);
    coverageOut = smoothstep(0.0f, 1.0f, coverageOut);

    // Base Cloud Type [0=Stratus, 0.35=Stratocumulus, 0.72=Cumulus, 1.0=Cumulonimbus]
    float baseTypeVal = 0.72f;
    if (gBaseCloudType == 0u) baseTypeVal = 0.08f;
    else if (gBaseCloudType == 1u) baseTypeVal = 0.38f;
    else if (gBaseCloudType == 2u) baseTypeVal = 0.72f;
    else baseTypeVal = 0.96f;

    float typeMod = (TileableFbm2D(uv + float2(0.11f, 0.63f), max(basePeriod, 2), 3, gSeed + 199u) - 0.5f) * 2.0f;
    float cloudTypeOut = saturate(baseTypeVal + typeMod * gTypeVariation * 0.45f);

    // Density Scale (B): gently tapered near footprint edges so silhouettes never saturate to 1.0
    float densityNoise = TileableFbm2D(uv + float2(0.53f, 0.29f), basePeriod * 3, 3, gSeed + 313u);
    float edgeSoftness = smoothstep(0.0f, 0.35f, coverageOut);
    float densityScaleOut = saturate(gDensityScaleBase * lerp(0.72f, 1.05f, densityNoise) * lerp(0.55f, 1.0f, edgeSoftness));

    gWeatherMapOut[dtid.xy] = float4(coverageOut, cloudTypeOut, densityScaleOut, 1.0f);
}
