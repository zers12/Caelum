#include "CloudDensity.hlsli"

cbuffer BakeCloudVolumeConstants : register(b0) {
    float3 gBoundsMinMeters;
    float  gBaseAltitudeMeters;
    float3 gBoundsMaxMeters;
    float  gLayerThicknessMeters;
    uint3  gVolumeRes;
    float  gWorldExtentMeters;
    float2 gWindDirectionXZ;
    float  gWindSkewMeters;
    float  gAnvilBias;
    uint   gSingleCloudMode;
    float3 gPad0;
};

Texture2D<float4>   gWeatherMap         : register(t0);
Texture2D<float>    gVerticalProfileLut : register(t1);
RWTexture3D<float4> gOutCloudVolume     : register(u0);

// Packs 3-channel volumetric modeling data per voxel (X, Y, Z slice):
// R = Dimensional Profile [0..1] (macro 3D envelope for empty-space skip + runtime noise up-rez)
// G = Detail Type [0..1]         (0.0 = Wispy evaporating edges <-> 1.0 = Billowy rising turrets)
// B = Density Scale [0..1]       (silhouette-protected post-erosion optical density multiplier)
// A = 1.0                        (alignment padding)
[numthreads(8, 8, 4)]
void CSBakeCloudVolume(uint3 dtid : SV_DispatchThreadID) {
    if (any(dtid >= gVolumeRes)) {
        return;
    }

    // Map (X = West->East, Y = South->North, Z = Bottom->Top Altitude Slice) into cropped world AABB
    float3 uvw = (float3(dtid) + 0.5f) / float3(gVolumeRes);
    float3 worldPos;
    worldPos.x = lerp(gBoundsMinMeters.x, gBoundsMaxMeters.x, uvw.x);
    worldPos.z = lerp(gBoundsMinMeters.z, gBoundsMaxMeters.z, uvw.y);
    worldPos.y = lerp(gBoundsMinMeters.y, gBoundsMaxMeters.y, uvw.z);

    CloudDensityParams cp = (CloudDensityParams)0;
    cp.baseAltitudeMeters   = gBaseAltitudeMeters;
    cp.layerThicknessMeters = gLayerThicknessMeters;
    cp.worldExtentMeters    = gWorldExtentMeters;
    cp.windSkewMeters       = gWindSkewMeters;
    cp.windDirectionXZ      = gWindDirectionXZ;
    cp.anvilBias            = gAnvilBias;
    cp.singleCloudMode      = gSingleCloudMode;

    CloudModelingSample cur = EvaluateCloudModelingFields(worldPos, cp, gWeatherMap, gVerticalProfileLut);
    if (cur.dimensionalProfile <= 1e-5f) {
        gOutCloudVolume[dtid] = float4(0.0f, 0.0f, 0.0f, 1.0f);
        return;
    }

    // Vertical density gradient biases detail type: increasing -> Billowy, decreasing -> Wispy
    float sliceDzMeters = (gBoundsMaxMeters.y - gBoundsMinMeters.y) / float(max(gVolumeRes.z, 1u));
    CloudModelingSample above = EvaluateCloudModelingFields(worldPos + float3(0.0f, sliceDzMeters, 0.0f), cp, gWeatherMap, gVerticalProfileLut);
    float verticalDelta = above.dimensionalProfile - cur.dimensionalProfile;
    float gradientBillowBias = clamp(verticalDelta * 2.5f, -0.25f, 0.25f);

    float silhouetteFade = smoothstep(0.0f, 0.24f, cur.dimensionalProfile);
    float detailType = saturate((cur.detailType + gradientBillowBias) * silhouetteFade);
    float safeDensityScale = saturate(cur.densityScale * lerp(0.35f, 1.0f, silhouetteFade));

    gOutCloudVolume[dtid] = float4(cur.dimensionalProfile, detailType, safeDensityScale, 1.0f);
}
