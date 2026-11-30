#include "NoiseLib.hlsli"

cbuffer NoiseGenConstants : register(b0) {
    uint3 gResolution;
    uint  gSeed;
};

RWTexture3D<float4> gOutNoise3D : register(u0);

// 4-channel 128^3 Base Cloud Noise Composite:
// R: Perlin-Worley composite = SaturateRemap(perlinFbm, 1.0 - worleyFbm, 1.0, 0.0, 1.0)
// G, B, A: Low / Med / High frequency inverted Worley octaves
[numthreads(8, 8, 4)]
void CSGenerateBaseNoise(uint3 dtid : SV_DispatchThreadID) {
    if (any(dtid >= gResolution)) {
        return;
    }
    float3 uvw = (float3(dtid) + 0.5f) / float3(gResolution);

    float perlinFbm = TileablePerlinFbm3D(uvw, 4, 4, gSeed);
    float worleyFbm = TileableWorleyFbm3D(uvw, 4, gSeed + 101u);
    float perlinWorley = SaturateRemap(perlinFbm, 1.0f - worleyFbm, 1.0f, 0.0f, 1.0f);

    float wLow  = TileableWorleyFbm3D(uvw, 6,  gSeed + 211u);
    float wMed  = TileableWorleyFbm3D(uvw, 12, gSeed + 307u);
    float wHigh = TileableWorleyFbm3D(uvw, 24, gSeed + 409u);

    gOutNoise3D[dtid] = float4(perlinWorley, wLow, wMed, wHigh);
}

// 32^3 High-Frequency Detail Noise:
// R, G, B: Billowy inverted Worley octaves (increasing density lobes)
// A: Wispy curly Perlin/scalloped erosion noise (decreasing density wisps)
[numthreads(8, 8, 4)]
void CSGenerateDetailNoise(uint3 dtid : SV_DispatchThreadID) {
    if (any(dtid >= gResolution)) {
        return;
    }
    float3 uvw = (float3(dtid) + 0.5f) / float3(gResolution);

    float billow0 = TileableInvertedWorley3D(uvw, 4,  gSeed + 503u);
    float billow1 = TileableInvertedWorley3D(uvw, 8,  gSeed + 607u);
    float billow2 = TileableInvertedWorley3D(uvw, 16, gSeed + 709u);

    // Inverted scalloped wisp structure
    float wispBase = TileablePerlinFbm3D(uvw, 6, 3, gSeed + 811u);
    float wispScallop = 1.0f - billow1;
    float wispy = saturate(wispBase * 0.55f + wispScallop * 0.45f);

    gOutNoise3D[dtid] = float4(billow0, billow1, billow2, wispy);
}
