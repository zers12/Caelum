#pragma once

#include "rhi/RhiTypes.h"
#include <d3d12.h>
#include <dxgi1_6.h>
#include <cstdint>

namespace caelum::rhi::dx12 {

inline DXGI_FORMAT ToDxgiFormat(TextureFormat format) {
    switch (format) {
    case TextureFormat::R32Float:
        return DXGI_FORMAT_R32_FLOAT;
    case TextureFormat::R8G8B8A8Unorm:
        return DXGI_FORMAT_R8G8B8A8_UNORM;
    case TextureFormat::R11G11B10Float:
        return DXGI_FORMAT_R11G11B10_FLOAT;
    case TextureFormat::R16G16B16A16Float:
        return DXGI_FORMAT_R16G16B16A16_FLOAT;
    case TextureFormat::Unknown:
        return DXGI_FORMAT_UNKNOWN;
    }
    return DXGI_FORMAT_UNKNOWN;
}

inline uint32_t GetFormatBytesPerPixel(TextureFormat format) {
    switch (format) {
    case TextureFormat::R32Float:
    case TextureFormat::R8G8B8A8Unorm:
    case TextureFormat::R11G11B10Float:
        return 4u;
    case TextureFormat::R16G16B16A16Float:
        return 8u;
    case TextureFormat::Unknown:
        return 0u;
    }
    return 0u;
}

inline D3D12_RESOURCE_STATES ToD3D12State(ResourceState state) {
    switch (state) {
    case ResourceState::Undefined:
    case ResourceState::Common:
        return D3D12_RESOURCE_STATE_COMMON;
    case ResourceState::ShaderRead:
        return D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
    case ResourceState::PixelShaderRead:
        return D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
    case ResourceState::AllShaderRead:
        return D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
    case ResourceState::UnorderedAccess:
        return D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
    case ResourceState::CopySource:
        return D3D12_RESOURCE_STATE_COPY_SOURCE;
    case ResourceState::CopyDest:
        return D3D12_RESOURCE_STATE_COPY_DEST;
    case ResourceState::RenderTarget:
        return D3D12_RESOURCE_STATE_RENDER_TARGET;
    case ResourceState::Present:
        return D3D12_RESOURCE_STATE_PRESENT;
    }
    return D3D12_RESOURCE_STATE_COMMON;
}

} // namespace caelum::rhi::dx12
