#include "AtmosphereCommon.hlsli"

cbuffer SkyBackgroundConstants : register(b0) {
    float3 gCamForward;
    float  gSunDiskCosAngle;
    float3 gCamRightScaled;
    float  gSunIlluminance;
    float3 gCamUpScaled;
    float  gPad0;
    float3 gCameraPosMeters;
    float  gPad1;
    float3 gSunDirection;
    float  gPad2;
    uint2  gOutputSize;
    float2 gPad3;
};

Texture2D<float4>   gTransmittanceLut : register(t0);
Texture2D<float4>   gSkyViewLut       : register(t1);
RWTexture2D<float4> gOutSceneHdr      : register(u0);

[numthreads(8, 8, 1)]
void CSSkyBackground(uint3 dtid : SV_DispatchThreadID) {
    if (dtid.x >= gOutputSize.x || dtid.y >= gOutputSize.y) {
        return;
    }

    float2 uv = (float2(dtid.xy) + 0.5f) / float2(gOutputSize);
    float2 ndc = float2(uv.x * 2.0f - 1.0f, 1.0f - uv.y * 2.0f);
    float3 rd = normalize(gCamForward + ndc.x * gCamRightScaled + ndc.y * gCamUpScaled);

    float3 skyRadiance = SampleSkyViewLut(gSkyViewLut, rd);

    // Limb-darkened Sun Disk rendered BEFORE clouds so cloud transmittance naturally occludes it
    float3 sunDir = normalize(gSunDirection);
    float cosAngle = dot(rd, sunDir);
    float r = kEarthRadiusMeters + max(gCameraPosMeters.y, 10.0f);
    if (cosAngle > gSunDiskCosAngle && !RayHitsGround(r, rd.y)) {
        float edgeT = saturate((cosAngle - gSunDiskCosAngle) / max(1.0f - gSunDiskCosAngle, 1e-6f));
        float limbDarkening = pow(edgeT, 0.42f);
        float3 sunTransmittance = SampleTransmittanceToTopAtmosphere(gTransmittanceLut, r, sunDir.y);
        skyRadiance += sunTransmittance * gSunIlluminance * 48.0f * limbDarkening;
    }

    gOutSceneHdr[dtid.xy] = float4(skyRadiance, 1.0f);
}
