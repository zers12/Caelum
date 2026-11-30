#include "Common.hlsli"

cbuffer BloomConstants : register(b0) {
    uint2  gTargetSize;
    float  gThreshold;
    float  gKnee;
};

Texture2D<float4>   gInputTex  : register(t0);
RWTexture2D<float4> gOutputTex : register(u0);

float3 PrefilterHighlight(float3 color, float threshold, float knee) {
    float br = max(color.r, max(color.g, color.b));
    float soft = clamp(br - threshold + knee, 0.0f, 2.0f * knee);
    soft = (soft * soft) / max(4.0f * knee, 1e-4f);
    float contrib = max(soft, br - threshold) / max(br, 1e-4f);
    return color * max(contrib, 0.0f);
}

[numthreads(8, 8, 1)]
void CSBloomPrefilterDownsample(uint3 dtid : SV_DispatchThreadID) {
    if (dtid.x >= gTargetSize.x || dtid.y >= gTargetSize.y) {
        return;
    }
    float2 uv = (float2(dtid.xy) + 0.5f) / float2(gTargetSize);
    float2 texel = 0.5f / float2(gTargetSize);

    float3 c0 = gInputTex.SampleLevel(gLinearClamp, uv + float2(-texel.x, -texel.y), 0).rgb;
    float3 c1 = gInputTex.SampleLevel(gLinearClamp, uv + float2( texel.x, -texel.y), 0).rgb;
    float3 c2 = gInputTex.SampleLevel(gLinearClamp, uv + float2(-texel.x,  texel.y), 0).rgb;
    float3 c3 = gInputTex.SampleLevel(gLinearClamp, uv + float2( texel.x,  texel.y), 0).rgb;
    float3 avg = (c0 + c1 + c2 + c3) * 0.25f;

    gOutputTex[dtid.xy] = float4(PrefilterHighlight(avg, gThreshold, gKnee), 1.0f);
}

[numthreads(8, 8, 1)]
void CSBloomDownsample(uint3 dtid : SV_DispatchThreadID) {
    if (dtid.x >= gTargetSize.x || dtid.y >= gTargetSize.y) {
        return;
    }
    float2 uv = (float2(dtid.xy) + 0.5f) / float2(gTargetSize);
    float2 t = 1.0f / float2(gTargetSize);

    // 5-tap Dual-Kawase downsample
    float3 sum = gInputTex.SampleLevel(gLinearClamp, uv, 0).rgb * 4.0f;
    sum += gInputTex.SampleLevel(gLinearClamp, uv + float2(-t.x, -t.y) * 0.5f, 0).rgb;
    sum += gInputTex.SampleLevel(gLinearClamp, uv + float2( t.x, -t.y) * 0.5f, 0).rgb;
    sum += gInputTex.SampleLevel(gLinearClamp, uv + float2(-t.x,  t.y) * 0.5f, 0).rgb;
    sum += gInputTex.SampleLevel(gLinearClamp, uv + float2( t.x,  t.y) * 0.5f, 0).rgb;

    gOutputTex[dtid.xy] = float4(sum / 8.0f, 1.0f);
}

[numthreads(8, 8, 1)]
void CSBloomUpsample(uint3 dtid : SV_DispatchThreadID) {
    if (dtid.x >= gTargetSize.x || dtid.y >= gTargetSize.y) {
        return;
    }
    float2 uv = (float2(dtid.xy) + 0.5f) / float2(gTargetSize);
    float2 t = 1.0f / float2(gTargetSize);

    // 9-tap tent filter + additive accumulation
    float3 s = 0.0f;
    s += gInputTex.SampleLevel(gLinearClamp, uv + float2(-t.x, -t.y), 0).rgb * 1.0f;
    s += gInputTex.SampleLevel(gLinearClamp, uv + float2( 0.0f, -t.y), 0).rgb * 2.0f;
    s += gInputTex.SampleLevel(gLinearClamp, uv + float2( t.x, -t.y), 0).rgb * 1.0f;
    s += gInputTex.SampleLevel(gLinearClamp, uv + float2(-t.x,  0.0f), 0).rgb * 2.0f;
    s += gInputTex.SampleLevel(gLinearClamp, uv,                      0).rgb * 4.0f;
    s += gInputTex.SampleLevel(gLinearClamp, uv + float2( t.x,  0.0f), 0).rgb * 2.0f;
    s += gInputTex.SampleLevel(gLinearClamp, uv + float2(-t.x,  t.y), 0).rgb * 1.0f;
    s += gInputTex.SampleLevel(gLinearClamp, uv + float2( 0.0f,  t.y), 0).rgb * 2.0f;
    s += gInputTex.SampleLevel(gLinearClamp, uv + float2( t.x,  t.y), 0).rgb * 1.0f;

    float3 existing = gOutputTex[dtid.xy].rgb;
    gOutputTex[dtid.xy] = float4(existing + (s / 16.0f) * 0.85f, 1.0f);
}
