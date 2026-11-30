#include "Common.hlsli"

cbuffer TonemapConstants : register(b0) {
    uint2 gOutputSize;
    float gExposureScale;
    float gBloomIntensity;
    uint  gTonemapMethod; // 0 = GT Tonemap (Uchimura), 1 = ACES Fitted, 2 = Linear
    float3 gPad0;
};

Texture2D<float4>   gSceneHdr : register(t0);
Texture2D<float4>   gBloomTex : register(t1);
RWTexture2D<float4> gOutLdr   : register(u0);

// Hajime Uchimura (Gran Turismo Sport, CEDEC 2017) GT Tonemap
float GtTonemapChannel(float x) {
    const float P = 1.0f;
    const float a = 1.0f;
    const float m = 0.22f;
    const float l = 0.40f;
    const float c = 1.33f;
    const float b = 0.0f;

    float l0 = ((P - m) * l) / a;
    float S0 = m + l0;
    float S1 = m + a * l0;
    float C2 = (a * P) / (P - S1);
    float CP = -C2 / P;

    float w0 = 1.0f - smoothstep(0.0f, m, x);
    float w2 = step(m + l0, x);
    float w1 = 1.0f - w0 - w2;

    float T = m * pow(max(x / m, 1e-6f), c) + b;
    float S = P - (P - S1) * exp(CP * (x - S0));
    float L = m + a * (x - m);

    return T * w0 + L * w1 + S * w2;
}

float3 GtTonemap(float3 x) {
    return float3(GtTonemapChannel(x.r), GtTonemapChannel(x.g), GtTonemapChannel(x.b));
}

float3 AcesFitted(float3 x) {
    const float a = 2.51f;
    const float b = 0.03f;
    const float c = 2.43f;
    const float d = 0.59f;
    const float e = 0.14f;
    return saturate((x * (a * x + b)) / (x * (c * x + d) + e));
}

float3 LinearToSrgb(float3 c) {
    c = max(c, 0.0f);
    float3 lo = c * 12.92f;
    float3 hi = 1.055f * pow(c, 1.0f / 2.4f) - 0.055f;
    return select(c <= 0.0031308f, lo, hi);
}

[numthreads(8, 8, 1)]
void CSTonemap(uint3 dtid : SV_DispatchThreadID) {
    if (dtid.x >= gOutputSize.x || dtid.y >= gOutputSize.y) {
        return;
    }

    float2 uv = (float2(dtid.xy) + 0.5f) / float2(gOutputSize);
    float3 hdr = gSceneHdr[dtid.xy].rgb;
    float3 bloom = gBloomTex.SampleLevel(gLinearClamp, uv, 0).rgb;

    float3 exposed = (hdr + bloom * gBloomIntensity) * gExposureScale;

    float3 mapped = exposed;
    if (gTonemapMethod == 0u) {
        mapped = GtTonemap(max(exposed, 0.0f));
    } else if (gTonemapMethod == 1u) {
        mapped = AcesFitted(max(exposed, 0.0f));
    } else {
        mapped = saturate(exposed);
    }

    float ign1 = AnimatedBlueNoiseJitter(dtid.xy, 0u);
    float ign2 = AnimatedBlueNoiseJitter(dtid.xy, 17u);
    float dither = (ign1 + ign2 - 1.0f) * (0.75f / 255.0f);
    gOutLdr[dtid.xy] = float4(saturate(LinearToSrgb(mapped) + dither), 1.0f);
}
