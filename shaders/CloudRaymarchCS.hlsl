#include "CloudLighting.hlsli"

cbuffer CloudRaymarchConstants : register(b0) {
    float3 gCamForward;
    float  gPadBasis0;
    float3 gCamRightScaled;
    float  gPadBasis1;
    float3 gCamUpScaled;
    float  gPadBasis2;
    float3 gCameraPosMeters;
    float  gBaseAltitudeMeters;
    float3 gSunDirection;
    float  gLayerThicknessMeters;
    float  gSunIlluminance;
    float  gWorldExtentMeters;
    float  gWindSkewMeters;
    float  gAnvilBias;
    float2 gWindDirectionXZ;
    float  gWindScrollMeters;
    float  gExtinctionScale;
    float  gPowderStrength;
    float  gHgForwardG;
    float  gHgBackwardG;
    float  gPhaseBlend;
    float  gMultiScatterStrength;
    float  gAmbientStrength;
    float  gDetailErosionStrength;
    float  gBaseNoiseScale;
    float  gDetailNoiseScale;
    float  gNearStepMeters;
    float  gFarStepOffsetMeters;
    uint   gMaxSteps;
    uint   gLightMarchSteps;
    uint   gEnableBayerDither;
    uint   gEnableBlueNoiseJitter;
    uint   gSingleCloudMode;
    uint   gFrameIndex;
    uint2  gRaymarchSize;
    float  gPad0;
};

Texture2D<float4>   gWeatherMap         : register(t0);
Texture2D<float>    gVerticalProfileLut : register(t1);
Texture3D<float4>   gBaseNoise3D        : register(t2);
Texture3D<float4>   gDetailNoise3D      : register(t3);
Texture2D<float4>   gTransmittanceLut   : register(t4);
Texture2D<float4>   gSkyViewLut         : register(t5);

RWTexture2D<float4> gOutCloudRgba       : register(u0); // RGB = In-scattered radiance, A = Transmittance
RWTexture2D<float>  gOutCloudDepth      : register(u1); // Transmittance-weighted cloud hit distance (meters)

static const float kMaxCloudDistanceMeters = 90000.0f;
static const float kNearUniformZoneMeters  = 500.0f;

float ComputeFineStep(float t, float closeStep, float farStepOffsetMeters) {
    float distPastNear = max(t - kNearUniformZoneMeters, 0.0f);
    return closeStep + (farStepOffsetMeters * distPastNear) / 11500.0f;
}

float AdvanceVirtualFineSteps(
    float t,
    uint stepCount,
    float closeStep,
    float farStepOffsetMeters,
    out float firstStep) {
    firstStep = ComputeFineStep(t, closeStep, farStepOffsetMeters);
    float nextT = t + firstStep;
    [unroll]
    for (uint i = 1u; i < 6u; ++i) {
        if (i < stepCount) {
            nextT += ComputeFineStep(nextT, closeStep, farStepOffsetMeters);
        }
    }
    return nextT;
}

bool ComputeCloudRayInterval(
    float3 camPos,
    float3 rd,
    float baseAlt,
    float topAlt,
    uint singleCloudMode,
    out float tStart,
    out float tEnd,
    out float subCloudSkipStart,
    out float subCloudSkipEnd) {
    subCloudSkipStart = 1e9f;
    subCloudSkipEnd = -1.0f;

    if (singleCloudMode != 0u) {
        float3 bMin = float3(-2600.0f, baseAlt, -2600.0f);
        float3 bMax = float3( 2600.0f, topAlt,   2600.0f);
        return IntersectRayAabb(camPos, rd, bMin, bMax, tStart, tEnd);
    }

    // Cancellation-free spherical planetary cloud shell intersection around Earth curvature
    float camAlt = camPos.y;
    float tInnerNear, tInnerFar;
    float tOuterNear, tOuterFar;
    bool hitOuter = IntersectRayPlanetaryAltSphere(camAlt, rd, topAlt, tOuterNear, tOuterFar);
    if (!hitOuter) {
        tStart = 0.0f;
        tEnd = -1.0f;
        return false;
    }
    bool hitInner = IntersectRayPlanetaryAltSphere(camAlt, rd, baseAlt, tInnerNear, tInnerFar);

    float tGroundNear, tGroundFar;
    bool hitGround = IntersectRayPlanetaryAltSphere(camAlt, rd, 0.0f, tGroundNear, tGroundFar) && (tGroundNear >= 0.0f);

    if (camAlt < baseAlt) {
        if (hitGround && tGroundNear < tInnerFar) {
            tStart = 0.0f;
            tEnd = -1.0f;
            return false;
        }
        tStart = max(tInnerFar, 0.0f);
        if (tStart >= kMaxCloudDistanceMeters) {
            tEnd = -1.0f;
            return false;
        }
        tEnd = min(tOuterFar, kMaxCloudDistanceMeters);
    } else if (camAlt <= topAlt) {
        tStart = 0.0f;
        if (hitInner && tInnerNear >= 0.0f) {
            if (hitGround || tInnerFar >= kMaxCloudDistanceMeters) {
                tEnd = min(tInnerNear, kMaxCloudDistanceMeters);
            } else {
                subCloudSkipStart = tInnerNear;
                subCloudSkipEnd = tInnerFar;
                tEnd = min(tOuterFar, kMaxCloudDistanceMeters);
            }
        } else {
            tEnd = min(tOuterFar, kMaxCloudDistanceMeters);
        }
    } else {
        if (hitGround && tGroundNear < tOuterNear) {
            tStart = 0.0f;
            tEnd = -1.0f;
            return false;
        }
        tStart = max(tOuterNear, 0.0f);
        if (tStart >= kMaxCloudDistanceMeters) {
            tEnd = -1.0f;
            return false;
        }
        if (hitInner && tInnerNear >= tStart) {
            if (hitGround || tInnerFar >= kMaxCloudDistanceMeters) {
                tEnd = min(tInnerNear, kMaxCloudDistanceMeters);
            } else {
                subCloudSkipStart = tInnerNear;
                subCloudSkipEnd = tInnerFar;
                tEnd = min(tOuterFar, kMaxCloudDistanceMeters);
            }
        } else {
            tEnd = min(tOuterFar, kMaxCloudDistanceMeters);
        }
    }
    return tEnd > tStart;
}

[numthreads(8, 8, 1)]
void CSCloudRaymarch(uint3 dtid : SV_DispatchThreadID) {
    if (dtid.x >= gRaymarchSize.x || dtid.y >= gRaymarchSize.y) {
        return;
    }

    float2 uv = (float2(dtid.xy) + 0.5f) / float2(gRaymarchSize);
    float2 ndc = float2(uv.x * 2.0f - 1.0f, 1.0f - uv.y * 2.0f);
    float3 rd = normalize(gCamForward + ndc.x * gCamRightScaled + ndc.y * gCamUpScaled);

    float topAlt = gBaseAltitudeMeters + gLayerThicknessMeters;
    float tStart, tEnd, subCloudSkipStart, subCloudSkipEnd;
    if (!ComputeCloudRayInterval(gCameraPosMeters, rd, gBaseAltitudeMeters, topAlt, gSingleCloudMode, tStart, tEnd, subCloudSkipStart, subCloudSkipEnd)) {
        gOutCloudRgba[dtid.xy] = float4(0.0f, 0.0f, 0.0f, 1.0f);
        gOutCloudDepth[dtid.xy] = kMaxCloudDistanceMeters;
        return;
    }

    CloudDensityParams cp;
    cp.baseAltitudeMeters    = gBaseAltitudeMeters;
    cp.layerThicknessMeters  = gLayerThicknessMeters;
    cp.worldExtentMeters     = gWorldExtentMeters;
    cp.windSkewMeters        = gWindSkewMeters;
    cp.windDirectionXZ       = gWindDirectionXZ;
    cp.windScrollMeters      = gWindScrollMeters;
    cp.anvilBias             = gAnvilBias;
    cp.baseNoiseScale        = gBaseNoiseScale;
    cp.detailNoiseScale      = gDetailNoiseScale;
    cp.detailErosionStrength = gDetailErosionStrength;
    cp.singleCloudMode       = gSingleCloudMode;

    float jitter = 0.5f;
    if (gEnableBayerDither != 0u && gEnableBlueNoiseJitter != 0u) {
        jitter = frac(Bayer4x4(dtid.xy) + AnimatedBlueNoiseJitter(dtid.xy, gFrameIndex));
    } else if (gEnableBayerDither != 0u) {
        jitter = Bayer4x4(dtid.xy);
    } else if (gEnableBlueNoiseJitter != 0u) {
        jitter = AnimatedBlueNoiseJitter(dtid.xy, gFrameIndex);
    }

    float3 sunDir = normalize(gSunDirection);
    float cosAngle = dot(rd, sunDir);

    // Directional sky ambient & aerial-perspective color along view azimuth
    float3 zenithAmbient  = SampleSkyViewLut(gSkyViewLut, float3(0.0f, 1.0f, 0.0f));
    float3 rayHorizonDir  = normalize(float3(rd.x, max(rd.y * 0.25f, 0.015f), rd.z));
    float3 directionalSky = SampleSkyViewLut(gSkyViewLut, rayHorizonDir);
    float3 skyAmbient     = lerp(directionalSky, zenithAmbient, 0.55f) * 1.35f;

    float closeStep = max(gNearStepMeters * 0.65f, 8.0f);
    float initialStep = ComputeFineStep(tStart, closeStep, gFarStepOffsetMeters);
    float t = tStart + jitter * initialStep;
    float prevT = t;
    float prevFirstStep = initialStep;
    uint  lastJumpSteps = 1u;
    uint  prevMacroSteps = 1u;
    uint  fineRefineBudget = 0u;
    bool  inMacroSkip = false;

    float pixelWorldPerMeter = (2.0f * length(gCamUpScaled)) / float(max(gRaymarchSize.y, 1u));

    float transmittance = 1.0f;
    float3 scatteredLight = 0.0f;
    float weightedDepthSum = 0.0f;
    float weightSum = 0.0f;

    uint tailReserve = clamp(gMaxSteps / 3u, 12u, 64u);
    [loop]
    for (uint stepIdx = 0; stepIdx < gMaxSteps && t < tEnd; ++stepIdx) {
        if (transmittance < 0.006f) {
            transmittance = 0.0f;
            break;
        }

        // Analytically jump across empty sub-cloud atmosphere chord when grazing below baseAlt
        if (t > subCloudSkipStart && t < subCloudSkipEnd) {
            float reenterStep = ComputeFineStep(subCloudSkipEnd, closeStep, gFarStepOffsetMeters);
            t = subCloudSkipEnd + jitter * reenterStep;
            prevT = t;
            prevFirstStep = reenterStep;
            lastJumpSteps = 1u;
            fineRefineBudget = 2u;
            inMacroSkip = false;
            continue;
        }

        uint stepsLeft = gMaxSteps - stepIdx;
        bool allowMultiSkip = (stepsLeft > 12u);

        float fineStep = ComputeFineStep(t, closeStep, gFarStepOffsetMeters);
        if (stepsLeft <= tailReserve) {
            float subCloudGap = max(min(subCloudSkipEnd, tEnd) - max(subCloudSkipStart, t), 0.0f);
            float remainingCloudDist = max((tEnd - t) - subCloudGap, 0.0f);
            float budgetStep = remainingCloudDist / float(max(stepsLeft, 1u));
            float ramp = 1.0f - float(stepsLeft - 1u) / float(max(tailReserve, 1u));
            fineStep = max(fineStep, lerp(fineStep, budgetStep, ramp * ramp));
        }

        // Keep 3D noise locked to pure Euclidean world space while modeling envelope follows planetary shell
        float3 rawSamplePos = gCameraPosMeters + rd * t;
        float3 modelPos = rawSamplePos;
        if (gSingleCloudMode == 0u) {
            modelPos.y = ComputeCurvedAltitudeMeters(gCameraPosMeters, rawSamplePos);
        }

        float farFade = 1.0f;
        if (gSingleCloudMode == 0u) {
            farFade = 1.0f - smoothstep(58000.0f, kMaxCloudDistanceMeters, t);
        }

        CloudModelingSample modeling = EvaluateCloudModelingFields(modelPos, cp, gWeatherMap, gVerticalProfileLut);
        if (modeling.dimensionalProfile * farFade > 0.001f) {
            // Rewind macro skip onto exact 1x virtual fine lattice upon entering weather footprint
            if (inMacroSkip) {
                inMacroSkip = false;
                t = prevT + prevFirstStep;
                lastJumpSteps = 1u;
                fineRefineBudget = prevMacroSteps;
                continue;
            }

            float sampleSpacing = max(fineStep, t * pixelWorldPerMeter);
            float emptyMargin = 0.0f;
            float density = UpRezCloudDensity(rawSamplePos, modeling, cp, gBaseNoise3D, gDetailNoise3D, sampleSpacing, emptyMargin) * farFade;
            if (density > 0.0005f) {
                // Rewind eroded-air skip onto exact 1x virtual fine lattice upon hitting cloud surface
                if (lastJumpSteps > 1u) {
                    t = prevT + prevFirstStep;
                    lastJumpSteps = 1u;
                    fineRefineBudget = 3u;
                    continue;
                }

                float sigmaE = density * gExtinctionScale;

                // Midpoint-stratified secondary light march with Euclidean 3D noise & curved shell envelope
                float lightOpticalDepth = 0.0f;
                float baseLightStep = clamp(gLayerThicknessMeters * 0.022f, 20.0f, 52.0f);
                float prevMarchDist = 0.0f;
                [loop]
                for (uint ls = 0; ls < gLightMarchSteps; ++ls) {
                    float segLen = baseLightStep * exp2(float(ls) * 0.58f);
                    float lightJitter = 0.25f + 0.50f * frac(jitter + float(ls + 1u) * 0.61803399f);
                    float marchDist = prevMarchDist + lightJitter * segLen;
                    prevMarchDist += segLen;

                    float3 lpRaw = rawSamplePos + sunDir * marchDist;
                    float3 lpModel = lpRaw;
                    if (gSingleCloudMode == 0u) {
                        lpModel.y = ComputeCurvedAltitudeMeters(gCameraPosMeters, lpRaw);
                    }
                    CloudModelingSample lm = EvaluateCloudModelingFields(lpModel, cp, gWeatherMap, gVerticalProfileLut);
                    if (lm.dimensionalProfile > 0.001f) {
                        float lightSpacing = (ls < 2u) ? max(segLen * 1.25f, sampleSpacing) : 1e6f;
                        float unusedMargin = 0.0f;
                        float ld = UpRezCloudDensity(lpRaw, lm, cp, gBaseNoise3D, gDetailNoise3D, lightSpacing, unusedMargin);
                        lightOpticalDepth += ld * gExtinctionScale * segLen;
                    }
                }

                float samplePlanetR = kEarthRadiusMeters + max(modelPos.y, 10.0f);
                float3 sunTransAtCloud = SampleTransmittanceToTopAtmosphere(gTransmittanceLut, samplePlanetR, sunDir.y);
                float3 sunIrradiance = sunTransAtCloud * gSunIlluminance;

                float3 lum = EvaluateCloudLightEnergy(
                    modelPos,
                    modeling,
                    lightOpticalDepth,
                    cosAngle,
                    sunIrradiance,
                    skyAmbient,
                    gHgForwardG,
                    gHgBackwardG,
                    gPhaseBlend,
                    gPowderStrength,
                    gMultiScatterStrength,
                    gAmbientStrength);

                // Analytical energy-conserving step integration
                float segmentEnd = (t < subCloudSkipStart) ? min(subCloudSkipStart, tEnd) : tEnd;
                float stepDt = min(fineStep, max(segmentEnd - t, 0.0f));
                float stepTrans = exp(-sigmaE * stepDt);
                float3 stepScatter = (lum * sigmaE - lum * sigmaE * stepTrans) / max(sigmaE, 1e-6f);

                // Aerial perspective fade into distant horizon atmosphere
                float aerialFade = exp(-t * 0.000018f);
                stepScatter = lerp(directionalSky * (1.0f - stepTrans), stepScatter, aerialFade);

                float stepWeight = transmittance * (1.0f - stepTrans);
                weightedDepthSum += stepWeight * (t + 0.5f * stepDt);
                weightSum += stepWeight;

                scatteredLight += transmittance * stepScatter;
                transmittance *= stepTrans;

                fineRefineBudget = 2u;
                inMacroSkip = false;
                prevT = t;
                prevFirstStep = fineStep;
                lastJumpSteps = 1u;
                t += fineStep;
            } else {
                // Signed-margin adaptive empty skip: 1x near thin wisps, up to 4x deep in empty eroded air
                uint erodedSkipSteps = 1u;
                if (allowMultiSkip) {
                    if (emptyMargin > 0.30f) {
                        erodedSkipSteps = 4u;
                    } else if (emptyMargin > 0.14f) {
                        erodedSkipSteps = 3u;
                    } else if (emptyMargin > 0.05f) {
                        erodedSkipSteps = 2u;
                    }
                }
                inMacroSkip = false;
                if (fineRefineBudget > 0u || erodedSkipSteps == 1u) {
                    if (fineRefineBudget > 0u) {
                        --fineRefineBudget;
                    }
                    prevT = t;
                    prevFirstStep = fineStep;
                    lastJumpSteps = 1u;
                    t += fineStep;
                } else {
                    prevT = t;
                    lastJumpSteps = erodedSkipSteps;
                    t = AdvanceVirtualFineSteps(t, erodedSkipSteps, closeStep, gFarStepOffsetMeters, prevFirstStep);
                }
            }
        } else {
            // Outside weather footprint: guaranteed zero density, advance 6 virtual fine steps and rewind on footprint entry
            if (fineRefineBudget > 0u || !allowMultiSkip) {
                if (fineRefineBudget > 0u) {
                    --fineRefineBudget;
                }
                inMacroSkip = false;
                prevT = t;
                prevFirstStep = fineStep;
                lastJumpSteps = 1u;
                t += fineStep;
            } else {
                inMacroSkip = true;
                prevMacroSteps = 6u;
                prevT = t;
                lastJumpSteps = 6u;
                t = AdvanceVirtualFineSteps(t, 6u, closeStep, gFarStepOffsetMeters, prevFirstStep);
            }
        }
    }

    float fallbackDepth = clamp(0.5f * (tStart + tEnd), 500.0f, kMaxCloudDistanceMeters);
    float hitDepth = (weightSum > 1e-4f) ? (weightedDepthSum / weightSum) : fallbackDepth;

    gOutCloudRgba[dtid.xy] = float4(scatteredLight, saturate(transmittance));
    gOutCloudDepth[dtid.xy] = hitDepth;
}
