#pragma once

#include <DirectXMath.h>
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace caelum::core {

struct Float2 {
    float x = 0.0f;
    float y = 0.0f;
};

struct Float3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

struct Float4 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float w = 0.0f;
};

struct Uint2 {
    uint32_t x = 0;
    uint32_t y = 0;
};

struct Uint3 {
    uint32_t x = 0;
    uint32_t y = 0;
    uint32_t z = 0;
};

struct Mat4 {
    float m[16] = {
        1.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 1.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 1.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 1.0f
    };
};

constexpr float kPi = 3.14159265358979323846f;

inline float DegreesToRadians(float degrees) {
    return degrees * (kPi / 180.0f);
}

inline float ClampFloat(float v, float lo, float hi) {
    return std::max(lo, std::min(v, hi));
}

inline float LerpFloat(float a, float b, float t) {
    return a + (b - a) * t;
}

inline Float3 CrossFloat3(const Float3& a, const Float3& b) {
    return Float3{
        a.y * b.z - a.z * b.y,
        a.z * b.x - a.x * b.z,
        a.x * b.y - a.y * b.x
    };
}

struct CameraRayBasis {
    Float3 forward{0.0f, 0.0f, 1.0f};
    Float3 rightScaled{1.0f, 0.0f, 0.0f};
    Float3 upScaled{0.0f, 1.0f, 0.0f};
};

inline Float3 NormalizeFloat3(const Float3& v) {
    const float lenSq = v.x * v.x + v.y * v.y + v.z * v.z;
    if (lenSq <= 1e-12f) {
        return Float3{0.0f, 1.0f, 0.0f};
    }
    const float invLen = 1.0f / std::sqrt(lenSq);
    return Float3{v.x * invLen, v.y * invLen, v.z * invLen};
}

inline Mat4 StoreRowMajor(DirectX::FXMMATRIX mat) {
    Mat4 out{};
    DirectX::XMFLOAT4X4 tmp{};
    DirectX::XMStoreFloat4x4(&tmp, mat);
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            out.m[r * 4 + c] = tmp.m[r][c];
        }
    }
    return out;
}

inline DirectX::XMMATRIX LoadRowMajor(const Mat4& mat) {
    DirectX::XMFLOAT4X4 tmp{};
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            tmp.m[r][c] = mat.m[r * 4 + c];
        }
    }
    return DirectX::XMLoadFloat4x4(&tmp);
}

inline Float3 ComputeSunDirectionFromAngles(float zenithDeg, float azimuthDeg) {
    const float zenith = DegreesToRadians(ClampFloat(zenithDeg, 0.0f, 179.0f));
    const float azimuth = DegreesToRadians(azimuthDeg);
    const float sinZ = std::sin(zenith);
    return NormalizeFloat3(Float3{
        sinZ * std::cos(azimuth),
        std::cos(zenith),
        sinZ * std::sin(azimuth)
    });
}

} // namespace caelum::core
