#include "NoiseLib.hlsli"

cbuffer WeatherBrushConstants : register(b0) {
    uint2  gMapSize;
    float2 gStrokeCenterUv;
    float  gBrushRadiusUv;
    float  gBrushFalloff;
    float  gBrushStrength;
    float  gTargetValue;
    float  gJitterStrength;
    float  gJitterFrequency;
    float  gStrokeSeed;
    float  gPad0;
    float4 gChannelWriteMask; // (1,0,0,0)=Coverage, (0,1,0,0)=Type, (0,0,1,0)=DensityScale
};

RWTexture2D<float4> gWeatherMapUav : register(u0);

[numthreads(8, 8, 1)]
void CSBrushWeather(uint3 dtid : SV_DispatchThreadID) {
    if (dtid.x >= gMapSize.x || dtid.y >= gMapSize.y) {
        return;
    }

    float2 uv = (float2(dtid.xy) + 0.5f) / float2(gMapSize);

    // Toroidal wrap-aware delta so strokes across Weather Map borders tile seamlessly
    float2 delta = uv - gStrokeCenterUv;
    delta -= round(delta);
    float radialDist = length(delta);

    if (radialDist > gBrushRadiusUv * 1.85f) {
        return;
    }

    // Two-octave 2D Simplex boundary displacement prevents artificial cylindrical cloud pillars
    float n1 = SimplexNoise2D(uv * gJitterFrequency + float2(gStrokeSeed, gStrokeSeed * 0.73f));
    float n2 = SimplexNoise2D(uv * (gJitterFrequency * 2.13f) - float2(gStrokeSeed * 1.31f, gStrokeSeed));
    float boundaryJitter = (n1 * 0.65f + n2 * 0.35f) * gJitterStrength * gBrushRadiusUv;

    float effectiveDist = max(radialDist + boundaryJitter, 0.0f);
    float innerRadius = gBrushRadiusUv * saturate(1.0f - gBrushFalloff);
    float weight = 1.0f - smoothstep(innerRadius, max(gBrushRadiusUv, innerRadius + 1e-4f), effectiveDist);
    if (weight <= 1e-4f) {
        return;
    }

    float4 current = gWeatherMapUav[dtid.xy];
    float4 blended = lerp(current, gTargetValue.xxxx, saturate(weight * gBrushStrength));

    // Preserve soft silhouette translucency when painting Density Scale (B) where Coverage (R) is thin
    if (gChannelWriteMask.z > 0.5f) {
        float coverageFade = smoothstep(0.0f, 0.25f, current.x);
        blended.z = min(blended.z, lerp(0.45f, 1.0f, coverageFade));
    }

    gWeatherMapUav[dtid.xy] = saturate(lerp(current, blended, gChannelWriteMask));
}
