#ifndef CAELUM_CLOUD_DENSITY_HLSLI
#define CAELUM_CLOUD_DENSITY_HLSLI

#include "Common.hlsli"

struct CloudModelingSample {
    float dimensionalProfile;
    float detailType;
    float densityScale;
    float heightFraction;
};

struct CloudDensityParams {
    float  baseAltitudeMeters;
    float  layerThicknessMeters;
    float  worldExtentMeters;
    float  windSkewMeters;
    float2 windDirectionXZ;
    float  windScrollMeters;
    float  anvilBias;
    float  baseNoiseScale;
    float  detailNoiseScale;
    float  detailErosionStrength;
    uint   singleCloudMode;
};

// Evaluates low-frequency 3D modeling fields (shared between Interactive Raymarch & Cloud Volume Baker)
CloudModelingSample EvaluateCloudModelingFields(
    float3 worldPos,
    CloudDensityParams p,
    Texture2D<float4> weatherMap,
    Texture2D<float>  verticalProfileLut) {
    CloudModelingSample outSample = (CloudModelingSample)0;

    float heightFrac = (worldPos.y - p.baseAltitudeMeters) / max(p.layerThicknessMeters, 1.0f);
    if (heightFrac <= 0.0f || heightFrac >= 1.0f) {
        return outSample;
    }
    outSample.heightFraction = heightFrac;

    // Height-dependent wind skew across cloud layer
    float2 skewedXZ = worldPos.xz - heightFrac * p.windDirectionXZ * p.windSkewMeters;

    float2 weatherUv = skewedXZ / max(p.worldExtentMeters, 100.0f) + 0.5f;
    float4 weather = weatherMap.SampleLevel(gLinearWrap, weatherUv, 0);

    float coverage     = weather.r;
    float cloudType    = weather.g;
    float densityScale = weather.b;

    // Single Cloud Sandbox mode: isolate a single art-directable cloud formation around world origin
    if (p.singleCloudMode != 0u) {
        float radialDist = length(skewedXZ);
        float sandboxEnvelope = 1.0f - smoothstep(650.0f, 2200.0f, radialDist);
        coverage = saturate(max(coverage, 0.72f) * sandboxEnvelope);
    }

    if (coverage <= 1e-4f) {
        return outSample;
    }

    // Upper-layer anvil inflation near cloud top
    float anvilExponent = SaturateRemap(heightFrac, 0.70f, 0.88f, 1.0f, lerp(1.0f, 0.45f, p.anvilBias * cloudType));
    coverage = pow(saturate(coverage), anvilExponent);

    float profileU = lerp(0.5f / 256.0f, 255.5f / 256.0f, saturate(heightFrac));
    float verticalProfile = verticalProfileLut.SampleLevel(gLinearClamp, float2(profileU, 0.5f), 0);
    // Modulate upper extent subtly by local Cloud Type (Stratus stays lower, Cumulus/Cb reaches full profile)
    float typeCeiling = lerp(0.45f, 1.0f, smoothstep(0.0f, 0.65f, cloudType));
    float heightTypeMask = 1.0f - smoothstep(typeCeiling * 0.85f, typeCeiling + 0.08f, heightFrac);
    verticalProfile *= heightTypeMask;

    float dimensionalProfile = saturate(verticalProfile * coverage);

    // Silhouette translucency protection:
    // Near outer edges (low dimensionalProfile), force wispy detail bias so Density Scale never creates opaque cutout borders
    float silhouetteFade = smoothstep(0.0f, 0.24f, dimensionalProfile);
    float detailType = saturate(cloudType * lerp(0.12f, 1.0f, silhouetteFade));

    outSample.dimensionalProfile = dimensionalProfile;
    outSample.detailType = detailType;
    outSample.densityScale = saturate(densityScale);
    return outSample;
}

// Up-rezzes Dimensional Profile using 128^3 Base Noise + per-octave Nyquist-filtered 32^3 Detail Noise
float UpRezCloudDensity(
    float3 worldPos,
    CloudModelingSample m,
    CloudDensityParams p,
    Texture3D<float4> baseNoise3D,
    Texture3D<float4> detailNoise3D,
    float sampleSpacingMeters,
    out float outEmptyMargin) {
    outEmptyMargin = 1.0f;
    if (m.dimensionalProfile <= 1e-4f) {
        return 0.0f;
    }

    float3 animOffset = float3(p.windDirectionXZ.x, 0.12f, p.windDirectionXZ.y) * p.windScrollMeters;
    float3 baseUvw = (worldPos - animOffset) * p.baseNoiseScale;

    float4 baseSample = baseNoise3D.SampleLevel(gLinearWrap, baseUvw, 0);
    float worleyFbm = baseSample.g * 0.625f + baseSample.b * 0.25f + baseSample.a * 0.125f;
    float baseComposite = SaturateRemap(baseSample.r, worleyFbm - 1.0f, 1.0f, 0.0f, 1.0f);

    // Erode dimensional profile without losing interior core density
    float baseThreshold = 1.0f - m.dimensionalProfile;
    outEmptyMargin = max(baseThreshold - baseComposite, 0.0f);
    float baseCloud = SaturateRemap(baseComposite, baseThreshold, 1.0f, 0.0f, 1.0f);
    if (baseCloud <= 1e-4f) {
        return 0.0f;
    }
    outEmptyMargin = 0.0f;

    float finalCloud = baseCloud;
    if (p.detailErosionStrength > 1e-4f) {
        // Analytical per-octave band-limiting toward exact spatial means prevents WASD step-aliasing & popping
        static const float kBillowMean = 0.446f;
        static const float kWispyMean  = 0.524f;

        float invDetailScale = 1.0f / max(p.detailNoiseScale, 1e-5f);
        float cell0 = invDetailScale * 0.25f;   // period 4
        float cell1 = invDetailScale * 0.125f;  // period 8
        float cell2 = invDetailScale * 0.0625f; // period 16

        float w0 = 1.0f - smoothstep(cell0 * 0.65f, cell0 * 1.60f, sampleSpacingMeters);
        float detailNoise = lerp(kWispyMean, 1.0f - kBillowMean, m.detailType);

        if (w0 > 0.001f) {
            float w1 = 1.0f - smoothstep(cell1 * 0.65f, cell1 * 1.60f, sampleSpacingMeters);
            float w2 = 1.0f - smoothstep(cell2 * 0.65f, cell2 * 1.60f, sampleSpacingMeters);

            float3 detailUvw = (worldPos - animOffset * 1.35f) * p.detailNoiseScale;
            float4 det = detailNoise3D.SampleLevel(gLinearWrap, detailUvw, 0);

            float b0 = lerp(kBillowMean, det.r, w0);
            float b1 = lerp(kBillowMean, det.g, w1);
            float b2 = lerp(kBillowMean, det.b, w2);
            float billowyDetail = b0 * 0.625f + b1 * 0.25f + b2 * 0.125f;
            float wispyDetail   = lerp(kWispyMean, det.a, w1);

            detailNoise = lerp(wispyDetail, 1.0f - billowyDetail, m.detailType);
        }

        // Erode edges while preserving dense interior core
        float erosionAmount = detailNoise * p.detailErosionStrength * (1.0f - m.dimensionalProfile * 0.72f);
        if (baseCloud <= erosionAmount + 1e-4f) {
            outEmptyMargin = max(erosionAmount - baseCloud, 0.0f) * 0.35f;
            return 0.0f;
        }
        finalCloud = SaturateRemap(baseCloud, erosionAmount, 1.0f, 0.0f, 1.0f);
    }

    // Apply Density Scale AFTER erosion + soft outer-edge feathering so silhouettes stay airy and translucent
    float edgeFeather = smoothstep(0.0f, 0.18f, m.dimensionalProfile);
    float bottomTaper = smoothstep(0.0f, 0.085f, m.heightFraction);
    return finalCloud * m.densityScale * edgeFeather * bottomTaper;
}

#endif // CAELUM_CLOUD_DENSITY_HLSLI
