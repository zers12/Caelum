#ifndef CAELUM_CLOUD_LIGHTING_HLSLI
#define CAELUM_CLOUD_LIGHTING_HLSLI

#include "AtmosphereCommon.hlsli"
#include "CloudDensity.hlsli"

float HenyeyGreensteinPhase(float cosAngle, float g) {
    float g2 = g * g;
    float num = 1.0f - g2;
    float denom = max(1.0f + g2 - 2.0f * g * cosAngle, 1e-4f);
    float invSqrt = rsqrt(denom);
    return num * invSqrt * invSqrt * invSqrt * (1.0f / (4.0f * kPi));
}

float DualLobeHenyeyGreenstein(float cosAngle, float gForward, float gBackward, float blend) {
    return lerp(
        HenyeyGreensteinPhase(cosAngle, gBackward),
        HenyeyGreensteinPhase(cosAngle, gForward),
        saturate(blend));
}

// Beer-Powder attenuation (darkens thin cloud crevices away from sun, brightens silver linings)
float EvaluatePowderEffect(float opticalDepth, float cosAngle, float powderStrength) {
    float powder = 1.0f - exp(-opticalDepth * 2.0f);
    float viewBlend = saturate((-cosAngle * 0.5f) + 0.5f);
    return lerp(1.0f, powder * 2.0f, saturate(powderStrength * viewBlend));
}

// Multi-octave Beer-Lambert scattering + interior bounce + ambient occlusion approximation
float3 EvaluateCloudLightEnergy(
    float3 samplePos,
    CloudModelingSample modeling,
    float opticalDepthToSun,
    float cosAngle,
    float3 sunIrradianceAtCloud,
    float3 skyAmbientColor,
    float gForward,
    float gBackward,
    float phaseBlend,
    float powderStrength,
    float multiScatterStrength,
    float ambientStrength) {
    float3 directEnergy = 0.0f;
    float attenuation = 1.0f;
    float contribution = 1.0f;
    float phaseEccentricity = 1.0f;

    float powder = EvaluatePowderEffect(opticalDepthToSun, cosAngle, powderStrength);

    [unroll]
    for (int octave = 0; octave < 3; ++octave) {
        float phase = DualLobeHenyeyGreenstein(
            cosAngle,
            gForward * phaseEccentricity,
            gBackward * phaseEccentricity,
            phaseBlend);
        float effectivePhase = phase * kPi * 0.85f + (octave > 0 ? 0.12f : 0.04f);
        float beer = exp(-opticalDepthToSun * 1.45f * attenuation);
        float octavePowder = (octave == 0) ? powder : lerp(1.0f, powder, 0.35f);
        directEnergy += contribution * beer * octavePowder * effectivePhase;

        attenuation *= 0.30f;
        contribution *= (0.50f * multiScatterStrength);
        phaseEccentricity *= 0.45f;
    }

    // Multiple-scattering interior bounce probability
    float msVolume = saturate(modeling.dimensionalProfile * 1.10f) *
                     exp(-opticalDepthToSun * 0.32f) *
                     pow(saturate(modeling.heightFraction + 0.12f), 0.85f);
    float secondaryPhase = HenyeyGreensteinPhase(cosAngle, 0.25f) * kPi * 0.7f + 0.08f;
    directEnergy += msVolume * secondaryPhase * multiScatterStrength * 0.35f;

    // Dimensional-profile ambient scattering approximation: pow(1.0 - dimensional_profile, 0.5)
    float ambientProb = pow(saturate(1.0f - modeling.dimensionalProfile * 0.78f), 0.5f);
    float heightAmbient = lerp(0.42f, 1.15f, modeling.heightFraction);
    float3 ambientEnergy = skyAmbientColor * ambientProb * heightAmbient * ambientStrength;

    return directEnergy * sunIrradianceAtCloud + ambientEnergy;
}

#endif // CAELUM_CLOUD_LIGHTING_HLSLI
