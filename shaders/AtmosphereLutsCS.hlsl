#include "AtmosphereCommon.hlsli"

cbuffer AtmosphereLutConstants : register(b0) {
    float3 gSunDirection;
    float  gSunIlluminance;
    float3 gCameraPosMeters;
    float  gMieTurbidity;
    float  gGroundAlbedo;
    uint2  gLutSize;
    float  gPad0;
};

Texture2D<float4>   gTransmittanceSrv : register(t0);
Texture2D<float4>   gMultiScatterSrv  : register(t1);
RWTexture2D<float4> gOutLut           : register(u0);

[numthreads(8, 8, 1)]
void CSTransmittanceLut(uint3 dtid : SV_DispatchThreadID) {
    if (dtid.x >= gLutSize.x || dtid.y >= gLutSize.y) {
        return;
    }
    float2 uv = (float2(dtid.xy) + 0.5f) / float2(gLutSize);
    float r, mu;
    UvToTransmittanceParams(uv, r, mu);

    float3 ro = float3(0.0f, r, 0.0f);
    float3 rd = float3(sqrt(max(0.0f, 1.0f - mu * mu)), mu, 0.0f);

    float tNear, tFar;
    IntersectRaySpherePositive(ro, rd, kAtmosphereTopRadiusMeters, tNear, tFar);

    const int kSteps = 40;
    float dt = max(tFar, 0.0f) / float(kSteps);
    float3 opticalDepth = 0.0f;

    for (int i = 0; i < kSteps; ++i) {
        float t = (float(i) + 0.5f) * dt;
        float3 p = ro + rd * t;
        float alt = length(p) - kEarthRadiusMeters;
        MediumSample m = SampleAtmosphereMedium(alt, gMieTurbidity);
        opticalDepth += m.extinction * dt;
    }

    gOutLut[dtid.xy] = float4(exp(-opticalDepth), 1.0f);
}

[numthreads(8, 8, 1)]
void CSMultiScatteringLut(uint3 dtid : SV_DispatchThreadID) {
    if (dtid.x >= gLutSize.x || dtid.y >= gLutSize.y) {
        return;
    }
    float2 uv = (float2(dtid.xy) + 0.5f) / float2(gLutSize);
    float cosSunZenith = uv.x * 2.0f - 1.0f;
    float r = kEarthRadiusMeters + uv.y * (kAtmosphereTopRadiusMeters - kEarthRadiusMeters) + 1.0f;

    float3 ro = float3(0.0f, r, 0.0f);
    float3 sunDir = float3(sqrt(max(0.0f, 1.0f - cosSunZenith * cosSunZenith)), cosSunZenith, 0.0f);

    // 8-direction spherical Fibonacci integration (Hillaire 2020)
    const int kDirs = 8;
    const int kSteps = 16;
    float3 luminanceSum = 0.0f;
    float3 fmsSum = 0.0f;
    const float invUniformPhase = 1.0f / (4.0f * kPi);

    for (int d = 0; d < kDirs; ++d) {
        float z = 1.0f - (2.0f * float(d) + 1.0f) / float(kDirs);
        float radial = sqrt(max(0.0f, 1.0f - z * z));
        float phi = float(d) * 2.39996323f;
        float3 rd = float3(radial * cos(phi), z, radial * sin(phi));

        float tNear, tTop;
        IntersectRaySpherePositive(ro, rd, kAtmosphereTopRadiusMeters, tNear, tTop);
        float tGroundNear, tGroundFar;
        bool hitsGround = IntersectRaySpherePositive(ro, rd, kEarthRadiusMeters, tGroundNear, tGroundFar) && (tGroundNear > 0.0f);
        float tMax = hitsGround ? tGroundNear : max(tTop, 0.0f);
        float dt = tMax / float(kSteps);

        float3 throughput = 1.0f;
        float3 L2nd = 0.0f;
        float3 fms = 0.0f;

        for (int s = 0; s < kSteps; ++s) {
            float t = (float(s) + 0.5f) * dt;
            float3 p = ro + rd * t;
            float pr = length(p);
            float3 up = p / pr;
            MediumSample med = SampleAtmosphereMedium(pr - kEarthRadiusMeters, gMieTurbidity);

            float3 stepTrans = exp(-med.extinction * dt);
            float3 scatterInt = (1.0f - stepTrans) / max(med.extinction, 1e-7f);

            float muSun = dot(up, sunDir);
            float3 sunVis = RayHitsGround(pr, muSun) ? 0.0f.xxx : SampleTransmittanceToTopAtmosphere(gTransmittanceSrv, pr, muSun);

            L2nd += throughput * med.scattering * invUniformPhase * sunVis * scatterInt;
            fms += throughput * med.scattering * scatterInt * invUniformPhase;
            throughput *= stepTrans;
        }

        if (hitsGround) {
            float3 pG = ro + rd * tMax;
            float3 nG = normalize(pG);
            float ndotl = saturate(dot(nG, sunDir));
            float3 sunVis = SampleTransmittanceToTopAtmosphere(gTransmittanceSrv, kEarthRadiusMeters + 2.0f, dot(nG, sunDir));
            L2nd += throughput * sunVis * ndotl * (gGroundAlbedo / kPi);
        }

        luminanceSum += L2nd * (4.0f * kPi / float(kDirs));
        fmsSum += fms * (4.0f * kPi / float(kDirs));
    }

    float3 psi = luminanceSum / max(1.0f - fmsSum, 0.05f);
    gOutLut[dtid.xy] = float4(psi, 1.0f);
}

[numthreads(8, 8, 1)]
void CSSkyViewLut(uint3 dtid : SV_DispatchThreadID) {
    if (dtid.x >= gLutSize.x || dtid.y >= gLutSize.y) {
        return;
    }
    float2 uv = (float2(dtid.xy) + 0.5f) / float2(gLutSize);

    float azimuth = (uv.x - 0.5f) * kTwoPi;
    float adjV = (uv.y < 0.5f) ? (1.0f - 2.0f * uv.y) : (uv.y * 2.0f - 1.0f);
    float elev = adjV * adjV * (kPi * 0.5f) * ((uv.y < 0.5f) ? -1.0f : 1.0f);

    float cosElev = cos(elev);
    float3 rd = normalize(float3(cosElev * cos(azimuth), sin(elev), cosElev * sin(azimuth)));

    float camAlt = max(gCameraPosMeters.y, 10.0f);
    float r = kEarthRadiusMeters + camAlt;
    float3 ro = float3(0.0f, r, 0.0f);

    float tNear, tTop;
    IntersectRaySpherePositive(ro, rd, kAtmosphereTopRadiusMeters, tNear, tTop);
    float tGroundNear, tGroundFar;
    bool hitsGround = IntersectRaySpherePositive(ro, rd, kEarthRadiusMeters, tGroundNear, tGroundFar) && (tGroundNear > 0.0f);
    float tMax = hitsGround ? tGroundNear : max(tTop, 0.0f);

    const int kSteps = 32;
    float dt = tMax / float(kSteps);
    float3 throughput = 1.0f;
    float3 radiance = 0.0f;

    float3 sunDir = normalize(gSunDirection);
    float cosTheta = dot(rd, sunDir);
    float phaseR = RayleighPhase(cosTheta);
    float phaseM = CornetteShanksMiePhase(cosTheta, kMieAnisotropyG);

    for (int i = 0; i < kSteps; ++i) {
        float t = (float(i) + 0.5f) * dt;
        float3 p = ro + rd * t;
        float pr = length(p);
        float3 up = p / pr;
        MediumSample med = SampleAtmosphereMedium(pr - kEarthRadiusMeters, gMieTurbidity);

        float3 stepTrans = exp(-med.extinction * dt);
        float3 scatterInt = (1.0f - stepTrans) / max(med.extinction, 1e-7f);

        float muSun = dot(up, sunDir);
        float3 sunVis = RayHitsGround(pr, muSun) ? 0.0f.xxx : SampleTransmittanceToTopAtmosphere(gTransmittanceSrv, pr, muSun);

        float2 msUv = saturate(float2(
            muSun * 0.5f + 0.5f,
            (pr - kEarthRadiusMeters) / (kAtmosphereTopRadiusMeters - kEarthRadiusMeters)));
        float3 multiScatter = gMultiScatterSrv.SampleLevel(gLinearClamp, msUv, 0).rgb;

        float3 singleScatter = (med.rayleighScattering * phaseR + med.mieScattering * phaseM) * sunVis;
        float3 inScatter = (singleScatter + med.scattering * multiScatter) * gSunIlluminance;

        radiance += throughput * inScatter * scatterInt;
        throughput *= stepTrans;
    }

    if (hitsGround) {
        float3 pG = ro + rd * tMax;
        float3 nG = normalize(pG);
        float muSun = dot(nG, sunDir);
        float3 sunVis = SampleTransmittanceToTopAtmosphere(gTransmittanceSrv, kEarthRadiusMeters + 2.0f, muSun);
        float3 groundColor = float3(gGroundAlbedo * 0.88f, gGroundAlbedo * 0.94f, gGroundAlbedo * 1.05f);
        radiance += throughput * groundColor * (saturate(muSun) * sunVis + 0.04f) * (gSunIlluminance / kPi);
    }

    gOutLut[dtid.xy] = float4(max(radiance, 0.0f), 1.0f);
}
