#ifndef CAELUM_ATMOSPHERE_COMMON_HLSLI
#define CAELUM_ATMOSPHERE_COMMON_HLSLI

#include "Common.hlsli"

// Earth atmosphere physical coefficients (1 / meters, Hillaire EGSR 2020)
static const float3 kRayleighScatteringBase = float3(5.802e-6f, 13.558e-6f, 33.1e-6f);
static const float  kRayleighScaleHeight    = 8000.0f;

static const float  kMieScatteringBase      = 3.996e-6f;
static const float  kMieAbsorptionBase      = 4.40e-6f;
static const float  kMieScaleHeight         = 1200.0f;
static const float  kMieAnisotropyG         = 0.80f;

static const float3 kOzoneAbsorptionBase    = float3(0.650e-6f, 1.881e-6f, 0.085e-6f);

struct MediumSample {
    float3 scattering;
    float3 extinction;
    float3 rayleighScattering;
    float  mieScattering;
};

MediumSample SampleAtmosphereMedium(float altitudeMeters, float mieTurbidity) {
    float h = max(altitudeMeters, 0.0f);
    float densityR = exp(-h / kRayleighScaleHeight);
    float densityM = exp(-h / kMieScaleHeight) * mieTurbidity;
    float densityO = max(0.0f, 1.0f - abs(h - 25000.0f) / 15000.0f);

    MediumSample s;
    s.rayleighScattering = kRayleighScatteringBase * densityR;
    s.mieScattering = kMieScatteringBase * densityM;
    float mieExt = (kMieScatteringBase + kMieAbsorptionBase) * densityM;
    float3 ozoneExt = kOzoneAbsorptionBase * densityO;

    s.scattering = s.rayleighScattering + s.mieScattering.xxx;
    s.extinction = s.rayleighScattering + mieExt.xxx + ozoneExt;
    return s;
}

float RayleighPhase(float cosTheta) {
    return (3.0f / (16.0f * kPi)) * (1.0f + cosTheta * cosTheta);
}

float CornetteShanksMiePhase(float cosTheta, float g) {
    float g2 = g * g;
    float num = 3.0f * (1.0f - g2) * (1.0f + cosTheta * cosTheta);
    float denom = (8.0f * kPi) * (2.0f + g2) * pow(max(1.0f + g2 - 2.0f * g * cosTheta, 1e-4f), 1.5f);
    return num / denom;
}

// Hillaire Transmittance LUT UV parameterization
float2 TransmittanceParamsToUv(float r, float mu) {
    float H = sqrt(max(0.0f, kAtmosphereTopRadiusMeters * kAtmosphereTopRadiusMeters - kEarthRadiusMeters * kEarthRadiusMeters));
    float rho = sqrt(max(0.0f, r * r - kEarthRadiusMeters * kEarthRadiusMeters));
    float discriminant = r * r * (mu * mu - 1.0f) + kAtmosphereTopRadiusMeters * kAtmosphereTopRadiusMeters;
    float d = max(0.0f, -r * mu + sqrt(max(discriminant, 0.0f)));
    float dMin = kAtmosphereTopRadiusMeters - r;
    float dMax = rho + H;
    float u = (d - dMin) / max(dMax - dMin, 1e-4f);
    float v = rho / max(H, 1e-4f);
    return saturate(float2(u, v));
}

void UvToTransmittanceParams(float2 uv, out float r, out float mu) {
    float H = sqrt(max(0.0f, kAtmosphereTopRadiusMeters * kAtmosphereTopRadiusMeters - kEarthRadiusMeters * kEarthRadiusMeters));
    float rho = H * uv.y;
    r = sqrt(rho * rho + kEarthRadiusMeters * kEarthRadiusMeters);
    float dMin = kAtmosphereTopRadiusMeters - r;
    float dMax = rho + H;
    float d = dMin + uv.x * (dMax - dMin);
    mu = (d == 0.0f) ? 1.0f : ((H * H - rho * rho - d * d) / (2.0f * r * d));
    mu = clamp(mu, -1.0f, 1.0f);
}

float3 SampleTransmittanceToTopAtmosphere(Texture2D<float4> transmittanceLut, float r, float mu) {
    float2 uv = TransmittanceParamsToUv(clamp(r, kEarthRadiusMeters + 1.0f, kAtmosphereTopRadiusMeters - 1.0f), clamp(mu, -1.0f, 1.0f));
    return transmittanceLut.SampleLevel(gLinearClamp, uv, 0).rgb;
}

bool RayHitsGround(float r, float mu) {
    return (mu < 0.0f) && ((r * r * (mu * mu - 1.0f) + kEarthRadiusMeters * kEarthRadiusMeters) >= 0.0f);
}

float3 SampleSkyViewLut(Texture2D<float4> skyViewLut, float3 rd) {
    float elev = asin(clamp(rd.y, -1.0f, 1.0f));
    float azimuth = atan2(rd.z, rd.x);
    float u = frac((azimuth / kTwoPi) + 0.5f);
    float normElev = sqrt(abs(elev) / (kPi * 0.5f));
    float v = (elev < 0.0f) ? (0.5f * (1.0f - normElev)) : (0.5f * (1.0f + normElev));
    return skyViewLut.SampleLevel(gLinearClamp, float2(u, saturate(v)), 0).rgb;
}

#endif // CAELUM_ATMOSPHERE_COMMON_HLSLI
