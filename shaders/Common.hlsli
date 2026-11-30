#ifndef CAELUM_COMMON_HLSLI
#define CAELUM_COMMON_HLSLI

static const float kPi = 3.14159265359f;
static const float kTwoPi = 6.28318530718f;
static const float kEarthRadiusMeters = 6360000.0f;
static const float kAtmosphereTopRadiusMeters = 6420000.0f;

SamplerState gLinearWrap  : register(s0);
SamplerState gLinearClamp : register(s1);
SamplerState gPointClamp  : register(s2);

float Remap(float value, float origMin, float origMax, float newMin, float newMax) {
    float denom = origMax - origMin;
    if (abs(denom) < 1e-6f) {
        return newMin;
    }
    return newMin + ((value - origMin) / denom) * (newMax - newMin);
}

float SaturateRemap(float value, float origMin, float origMax, float newMin, float newMax) {
    float denom = origMax - origMin;
    if (abs(denom) < 1e-6f) {
        return newMin;
    }
    float t = saturate((value - origMin) / denom);
    return lerp(newMin, newMax, t);
}

float Bayer4x4(uint2 pixel) {
    static const float kMatrix[16] = {
         0.0f / 16.0f,  8.0f / 16.0f,  2.0f / 16.0f, 10.0f / 16.0f,
        12.0f / 16.0f,  4.0f / 16.0f, 14.0f / 16.0f,  6.0f / 16.0f,
         3.0f / 16.0f, 11.0f / 16.0f,  1.0f / 16.0f,  9.0f / 16.0f,
        15.0f / 16.0f,  7.0f / 16.0f, 13.0f / 16.0f,  5.0f / 16.0f
    };
    uint idx = (pixel.y & 3u) * 4u + (pixel.x & 3u);
    return kMatrix[idx];
}

// Jimenez Interleaved Gradient Noise + golden-ratio frame animation (low-discrepancy blue-noise-like jitter)
float AnimatedBlueNoiseJitter(uint2 pixel, uint frameIndex) {
    float2 p = float2(pixel) + float(frameIndex % 64u) * float2(5.588238f, 3.297451f);
    return frac(52.9829189f * frac(dot(p, float2(0.06711056f, 0.00583715f))));
}

bool IntersectRaySpherePositive(float3 ro, float3 rd, float radius, out float tNear, out float tFar) {
    float b = dot(ro, rd);
    float c = dot(ro, ro) - radius * radius;
    float disc = b * b - c;
    if (disc < 0.0f) {
        tNear = 0.0f;
        tFar = -1.0f;
        return false;
    }
    float s = sqrt(disc);
    if (b >= 0.0f) {
        float q = -(b + s);
        tNear = q;
        tFar = (abs(q) > 1e-6f) ? (c / q) : 0.0f;
    } else {
        float q = -b + s;
        tNear = (abs(q) > 1e-6f) ? (c / q) : 0.0f;
        tFar = q;
    }
    return tFar > 0.0f;
}

bool IntersectRayPlanetaryAltSphere(float camAlt, float3 rd, float shellAlt, out float tNear, out float tFar) {
    float roY = kEarthRadiusMeters + camAlt;
    float b = roY * rd.y;
    float deltaAlt = camAlt - shellAlt;
    float c = deltaAlt * (2.0f * kEarthRadiusMeters + camAlt + shellAlt);
    float disc = b * b - c;
    if (disc < 0.0f) {
        tNear = 0.0f;
        tFar = -1.0f;
        return false;
    }
    float s = sqrt(disc);
    if (b >= 0.0f) {
        float q = -(b + s);
        tNear = q;
        tFar = (abs(q) > 1e-6f) ? (c / q) : 0.0f;
    } else {
        float q = -b + s;
        tNear = (abs(q) > 1e-6f) ? (c / q) : 0.0f;
        tFar = q;
    }
    return tFar > 0.0f;
}

float ComputeCurvedAltitudeMeters(float3 camPos, float3 samplePos) {
    float2 dXZ = samplePos.xz - camPos.xz;
    float horizSq = dot(dXZ, dXZ);
    float y = samplePos.y;
    float num = horizSq + y * (2.0f * kEarthRadiusMeters + y);
    return num / (sqrt(max(kEarthRadiusMeters * kEarthRadiusMeters + num, 1.0f)) + kEarthRadiusMeters);
}

bool IntersectRayAabb(float3 ro, float3 rd, float3 bMin, float3 bMax, out float tEnter, out float tExit) {
    float3 invDir = 1.0f / select(abs(rd) < 1e-6f, float3(1e-6f, 1e-6f, 1e-6f), rd);
    float3 t0 = (bMin - ro) * invDir;
    float3 t1 = (bMax - ro) * invDir;
    float3 tSmaller = min(t0, t1);
    float3 tBigger = max(t0, t1);
    tEnter = max(max(tSmaller.x, tSmaller.y), max(tSmaller.z, 0.0f));
    tExit = min(min(tBigger.x, tBigger.y), tBigger.z);
    return tExit > tEnter;
}

#endif // CAELUM_COMMON_HLSLI
