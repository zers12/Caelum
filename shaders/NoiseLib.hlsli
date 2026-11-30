#ifndef CAELUM_NOISE_LIB_HLSLI
#define CAELUM_NOISE_LIB_HLSLI

#include "Common.hlsli"

// --- Integer Hash Helpers ---
uint HashUint(uint x) {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}

float3 Hash33Tileable(int3 cell, int period, uint seed) {
    int3 wrapped = ((cell % period) + period) % period;
    uint h = HashUint(uint(wrapped.x) * 73856093u ^ uint(wrapped.y) * 19349663u ^ uint(wrapped.z) * 83492791u ^ seed);
    uint hx = HashUint(h ^ 0x9e3779b9u);
    uint hy = HashUint(h ^ 0x85ebca6bu);
    uint hz = HashUint(h ^ 0xc2b2ae35u);
    return float3(hx & 0xffffu, hy & 0xffffu, hz & 0xffffu) / 65535.0f;
}

// --- 2D Simplex Noise [-1, 1] for Organic Brush Jitter ---
float2 Hash22Simplex(float2 p) {
    p = float2(dot(p, float2(127.1f, 311.7f)), dot(p, float2(269.5f, 183.3f)));
    return -1.0f + 2.0f * frac(sin(p) * 43758.5453123f);
}

float SimplexNoise2D(float2 p) {
    const float K1 = 0.366025404f; // (sqrt(3)-1)/2
    const float K2 = 0.211324865f; // (3-sqrt(3))/6

    float2 i = floor(p + (p.x + p.y) * K1);
    float2 a = p - i + (i.x + i.y) * K2;
    float m = step(a.y, a.x);
    float2 o = float2(m, 1.0f - m);
    float2 b = a - o + K2;
    float2 c = a - 1.0f + 2.0f * K2;

    float3 h = max(0.5f - float3(dot(a, a), dot(b, b), dot(c, c)), 0.0f);
    float3 n = h * h * h * h * float3(
        dot(a, Hash22Simplex(i + 0.0f)),
        dot(b, Hash22Simplex(i + o)),
        dot(c, Hash22Simplex(i + 1.0f)));
    return dot(n, float3(70.0f, 70.0f, 70.0f));
}

// --- Tileable 2D Value/Gradient Noise [0, 1] for Weather Map Generation ---
float TileableNoise2D(float2 uv, int period, uint seed) {
    float2 p = uv * float(period);
    int2 i0 = int2(floor(p));
    float2 f = frac(p);
    float2 u = f * f * f * (f * (f * 6.0f - 15.0f) + 10.0f);

    float n00 = Hash33Tileable(int3(i0.x + 0, i0.y + 0, 0), period, seed).x;
    float n10 = Hash33Tileable(int3(i0.x + 1, i0.y + 0, 0), period, seed).x;
    float n01 = Hash33Tileable(int3(i0.x + 0, i0.y + 1, 0), period, seed).x;
    float n11 = Hash33Tileable(int3(i0.x + 1, i0.y + 1, 0), period, seed).x;

    return lerp(lerp(n00, n10, u.x), lerp(n01, n11, u.x), u.y);
}

float TileableFbm2D(float2 uv, int basePeriod, int octaves, uint seed) {
    float sum = 0.0f;
    float amp = 0.5f;
    float norm = 0.0f;
    int period = max(basePeriod, 1);
    for (int i = 0; i < octaves; ++i) {
        sum += amp * TileableNoise2D(uv, period, seed + uint(i) * 101u);
        norm += amp;
        amp *= 0.5f;
        period *= 2;
    }
    return sum / max(norm, 1e-5f);
}

// --- Tileable 3D Gradient Perlin Noise [0, 1] ---
float GradientDot3D(int3 cell, float3 f, int period, uint seed) {
    float3 g = Hash33Tileable(cell, period, seed) * 2.0f - 1.0f;
    return dot(normalize(g + 1e-4f), f);
}

float TileablePerlin3D(float3 uvw, int period, uint seed) {
    float3 p = uvw * float(period);
    int3 i0 = int3(floor(p));
    float3 f = frac(p);
    float3 u = f * f * f * (f * (f * 6.0f - 15.0f) + 10.0f);

    float n000 = GradientDot3D(i0 + int3(0, 0, 0), f - float3(0, 0, 0), period, seed);
    float n100 = GradientDot3D(i0 + int3(1, 0, 0), f - float3(1, 0, 0), period, seed);
    float n010 = GradientDot3D(i0 + int3(0, 1, 0), f - float3(0, 1, 0), period, seed);
    float n110 = GradientDot3D(i0 + int3(1, 1, 0), f - float3(1, 1, 0), period, seed);
    float n001 = GradientDot3D(i0 + int3(0, 0, 1), f - float3(0, 0, 1), period, seed);
    float n101 = GradientDot3D(i0 + int3(1, 0, 1), f - float3(1, 0, 1), period, seed);
    float n011 = GradientDot3D(i0 + int3(0, 1, 1), f - float3(0, 1, 1), period, seed);
    float n111 = GradientDot3D(i0 + int3(1, 1, 1), f - float3(1, 1, 1), period, seed);

    float nx00 = lerp(n000, n100, u.x);
    float nx10 = lerp(n010, n110, u.x);
    float nx01 = lerp(n001, n101, u.x);
    float nx11 = lerp(n011, n111, u.x);
    float nxy0 = lerp(nx00, nx10, u.y);
    float nxy1 = lerp(nx01, nx11, u.y);
    return saturate(lerp(nxy0, nxy1, u.z) * 0.75f + 0.5f);
}

float TileablePerlinFbm3D(float3 uvw, int basePeriod, int octaves, uint seed) {
    float sum = 0.0f;
    float amp = 0.5f;
    float norm = 0.0f;
    int period = basePeriod;
    for (int i = 0; i < octaves; ++i) {
        sum += amp * TileablePerlin3D(uvw, period, seed + uint(i) * 37u);
        norm += amp;
        amp *= 0.5f;
        period *= 2;
    }
    return saturate(sum / max(norm, 1e-5f));
}

// --- Tileable 3D Inverted Worley (Cellular Billow) Noise [0, 1] ---
float TileableInvertedWorley3D(float3 uvw, int period, uint seed) {
    float3 p = uvw * float(period);
    int3 baseCell = int3(floor(p));
    float3 localPos = frac(p);

    float minDistSq = 4.0f;
    [unroll]
    for (int dz = -1; dz <= 1; ++dz) {
        [unroll]
        for (int dy = -1; dy <= 1; ++dy) {
            [unroll]
            for (int dx = -1; dx <= 1; ++dx) {
                int3 offset = int3(dx, dy, dz);
                float3 feature = float3(offset) + Hash33Tileable(baseCell + offset, period, seed);
                float3 diff = feature - localPos;
                minDistSq = min(minDistSq, dot(diff, diff));
            }
        }
    }
    return saturate(1.0f - sqrt(minDistSq));
}

float TileableWorleyFbm3D(float3 uvw, int basePeriod, uint seed) {
    float w0 = TileableInvertedWorley3D(uvw, basePeriod, seed);
    float w1 = TileableInvertedWorley3D(uvw, basePeriod * 2, seed + 17u);
    float w2 = TileableInvertedWorley3D(uvw, basePeriod * 4, seed + 53u);
    return saturate(w0 * 0.625f + w1 * 0.25f + w2 * 0.125f);
}

#endif // CAELUM_NOISE_LIB_HLSLI
