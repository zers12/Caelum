#include "Common.hlsli"

cbuffer CloudCompositeConstants : register(b0) {
    float3 gCamForward;
    float  gCloudBaseAltMeters;
    float3 gCamRightScaled;
    float  gCloudTopAltMeters;
    float3 gCamUpScaled;
    float  gPadBasis2;
    row_major float4x4 gPrevViewProj;
    float3 gCameraPosMeters;
    float  gTemporalAlpha;
    float3 gWindDisplacement;
    float  gPadWind;
    uint2  gFullSize;
    uint2  gRaymarchSize;
    uint   gEnableTemporal;
    uint   gHistoryValid;
    float2 gPadEnd;
};

Texture2D<float4>   gCloudCurrent  : register(t0);
Texture2D<float4>   gCloudHistory  : register(t1);
Texture2D<float>    gCloudDepth    : register(t2);
RWTexture2D<float4> gSceneHdrUav   : register(u0); // Sky+Sun input -> Composited Sky+Clouds output
RWTexture2D<float4> gNewHistoryUav : register(u1);

[numthreads(8, 8, 1)]
void CSCloudComposite(uint3 dtid : SV_DispatchThreadID) {
    if (dtid.x >= gFullSize.x || dtid.y >= gFullSize.y) {
        return;
    }

    float2 uv = (float2(dtid.xy) + 0.5f) / float2(gFullSize);
    float4 currentCloud = gCloudCurrent.SampleLevel(gLinearClamp, uv, 0);

    float4 resolvedCloud = currentCloud;
    if (gEnableTemporal != 0u && gHistoryValid != 0u) {
        float2 ndc = float2(uv.x * 2.0f - 1.0f, 1.0f - uv.y * 2.0f);
        float3 rayDir = normalize(gCamForward + ndc.x * gCamRightScaled + ndc.y * gCamUpScaled);

        // Closest-depth dilation across immediate raymarch texels protects cloud silhouettes against background sky
        float2 rmTexel = 1.0f / float2(max(gRaymarchSize, uint2(1u, 1u)));
        float dC = gCloudDepth.SampleLevel(gPointClamp, uv, 0);
        float dN = gCloudDepth.SampleLevel(gPointClamp, uv + float2(0.0f, -rmTexel.y), 0);
        float dS = gCloudDepth.SampleLevel(gPointClamp, uv + float2(0.0f,  rmTexel.y), 0);
        float dW = gCloudDepth.SampleLevel(gPointClamp, uv + float2(-rmTexel.x, 0.0f), 0);
        float dE = gCloudDepth.SampleLevel(gPointClamp, uv + float2( rmTexel.x, 0.0f), 0);
        float reprojDist = min(dC, min(min(dN, dS), min(dW, dE)));

        // Reproject exact 3D cloud hit position (accounting for wind advection between frames)
        float3 prevWorldPos = (gCameraPosMeters + rayDir * reprojDist) - gWindDisplacement;
        float4 prevClip = mul(float4(prevWorldPos, 1.0f), gPrevViewProj);
        if (prevClip.w > 0.0f) {
            float2 prevNdc = prevClip.xy / prevClip.w;
            float2 prevUv = float2(prevNdc.x * 0.5f + 0.5f, 0.5f - prevNdc.y * 0.5f);
            if (all(prevUv >= 0.001f) && all(prevUv <= 0.999f)) {
                float4 history = gCloudHistory.SampleLevel(gLinearClamp, prevUv, 0);

                // True 3x3 neighborhood at 1-raymarch-texel stride spans all jitter phases without parity aliasing
                float4 m1 = 0.0f;
                float4 m2 = 0.0f;
                float4 min9 =  1e9f;
                float4 max9 = -1e9f;
                [unroll]
                for (int dy = -1; dy <= 1; ++dy) {
                    [unroll]
                    for (int dx = -1; dx <= 1; ++dx) {
                        float4 s = gCloudCurrent.SampleLevel(gLinearClamp, uv + float2(dx, dy) * rmTexel, 0);
                        m1 += s;
                        m2 += s * s;
                        min9 = min(min9, s);
                        max9 = max(max9, s);
                    }
                }
                m1 *= (1.0f / 9.0f);
                m2 *= (1.0f / 9.0f);
                float4 sigma = sqrt(max(m2 - m1 * m1, 0.0f));

                float velPixels = length((prevUv - uv) * float2(gFullSize));
                float motion = saturate(velPixels / 10.0f);
                float gamma = lerp(1.65f, 0.90f, motion);

                float4 clipMin = max(min9, m1 - gamma * sigma);
                float4 clipMax = min(max9, m1 + gamma * sigma);
                history = clamp(history, clipMin, clipMax);

                float borderDist = min(min(prevUv.x, 1.0f - prevUv.x), min(prevUv.y, 1.0f - prevUv.y));
                float borderFade = smoothstep(0.001f, 0.015f, borderDist);
                float alpha = saturate(lerp(gTemporalAlpha, max(gTemporalAlpha, 0.35f), motion));
                resolvedCloud = lerp(currentCloud, lerp(history, currentCloud, alpha), borderFade);
            }
        }
    }

    gNewHistoryUav[dtid.xy] = resolvedCloud;

    // Alpha composite over Sky + Sun Disk HDR: Sun naturally hides behind cloud transmittance!
    float3 skyWithSun = gSceneHdrUav[dtid.xy].rgb;
    float3 finalHdr = skyWithSun * saturate(resolvedCloud.a) + resolvedCloud.rgb;
    gSceneHdrUav[dtid.xy] = float4(max(finalHdr, 0.0f), 1.0f);
}
