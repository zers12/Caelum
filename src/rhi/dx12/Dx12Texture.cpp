#include "rhi/dx12/Dx12Texture.h"
#include "core/Win32Result.h"
#include "rhi/dx12/Dx12FormatUtils.h"
#include <algorithm>

namespace caelum::rhi::dx12 {

Dx12Texture::Dx12Texture(ID3D12Device* device, Dx12DescriptorHeap& srvUavHeap, const TextureDesc& desc)
    : m_srvUavHeap(&srvUavHeap),
      m_dimension(desc.dimension),
      m_width(std::max(desc.width, 1u)),
      m_height(std::max(desc.height, 1u)),
      m_depth(desc.dimension == TextureDimension::Texture3D ? std::max(desc.depth, 1u) : 1u),
      m_mipLevels(std::max(desc.mipLevels, 1u)),
      m_format(desc.format),
      m_state(desc.initialState),
      m_hasChannelSwizzles(desc.dimension == TextureDimension::Texture2D && desc.createChannelSwizzleViews) {
    const DXGI_FORMAT dxgiFormat = ToDxgiFormat(m_format);

    D3D12_HEAP_PROPERTIES heapProps = {};
    heapProps.Type = D3D12_HEAP_TYPE_DEFAULT;

    D3D12_RESOURCE_DESC resDesc = {};
    resDesc.Dimension = (m_dimension == TextureDimension::Texture3D)
                            ? D3D12_RESOURCE_DIMENSION_TEXTURE3D
                            : D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    resDesc.Width = m_width;
    resDesc.Height = m_height;
    resDesc.DepthOrArraySize = static_cast<UINT16>(m_depth);
    resDesc.MipLevels = static_cast<UINT16>(m_mipLevels);
    resDesc.Format = dxgiFormat;
    resDesc.SampleDesc.Count = 1;
    resDesc.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;
    resDesc.Flags = desc.allowUnorderedAccess ? D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS : D3D12_RESOURCE_FLAG_NONE;

    core::ThrowIfFailed(
        device->CreateCommittedResource(
            &heapProps,
            D3D12_HEAP_FLAG_NONE,
            &resDesc,
            ToD3D12State(m_state),
            nullptr,
            IID_PPV_ARGS(&m_resource)),
        "Dx12Texture::CreateCommittedResource");

    // Primary SRV
    m_srv = m_srvUavHeap->Allocate();
    D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
    srvDesc.Format = dxgiFormat;
    srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    if (m_dimension == TextureDimension::Texture3D) {
        srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE3D;
        srvDesc.Texture3D.MostDetailedMip = 0;
        srvDesc.Texture3D.MipLevels = m_mipLevels;
    } else {
        srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        srvDesc.Texture2D.MostDetailedMip = 0;
        srvDesc.Texture2D.MipLevels = m_mipLevels;
    }
    device->CreateShaderResourceView(m_resource.Get(), &srvDesc, m_srv.cpu);

    // Optional single-channel grayscale swizzle SRVs for 2D preview UI
    if (m_hasChannelSwizzles) {
        const UINT mappings[3] = {
            D3D12_ENCODE_SHADER_4_COMPONENT_MAPPING(0, 0, 0, D3D12_SHADER_COMPONENT_MAPPING_FORCE_VALUE_1),
            D3D12_ENCODE_SHADER_4_COMPONENT_MAPPING(1, 1, 1, D3D12_SHADER_COMPONENT_MAPPING_FORCE_VALUE_1),
            D3D12_ENCODE_SHADER_4_COMPONENT_MAPPING(2, 2, 2, D3D12_SHADER_COMPONENT_MAPPING_FORCE_VALUE_1)
        };
        for (uint32_t c = 0; c < 3; ++c) {
            m_channelSrvs[c] = m_srvUavHeap->Allocate();
            D3D12_SHADER_RESOURCE_VIEW_DESC chDesc = srvDesc;
            chDesc.Shader4ComponentMapping = mappings[c];
            device->CreateShaderResourceView(m_resource.Get(), &chDesc, m_channelSrvs[c].cpu);
        }
    }

    // Optional UAV
    if (desc.allowUnorderedAccess) {
        m_uav = m_srvUavHeap->Allocate();
        D3D12_UNORDERED_ACCESS_VIEW_DESC uavDesc = {};
        uavDesc.Format = dxgiFormat;
        if (m_dimension == TextureDimension::Texture3D) {
            uavDesc.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE3D;
            uavDesc.Texture3D.MipSlice = 0;
            uavDesc.Texture3D.FirstWSlice = 0;
            uavDesc.Texture3D.WSize = m_depth;
        } else {
            uavDesc.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2D;
            uavDesc.Texture2D.MipSlice = 0;
        }
        device->CreateUnorderedAccessView(m_resource.Get(), nullptr, &uavDesc, m_uav.cpu);
    }
}

Dx12Texture::~Dx12Texture() {
    if (m_srvUavHeap != nullptr) {
        if (m_srv.IsValid()) {
            m_srvUavHeap->Free(m_srv.index);
        }
        if (m_uav.IsValid()) {
            m_srvUavHeap->Free(m_uav.index);
        }
        for (auto& ch : m_channelSrvs) {
            if (ch.IsValid()) {
                m_srvUavHeap->Free(ch.index);
            }
        }
    }
    m_srv = {};
    m_uav = {};
    m_channelSrvs.fill({});
    m_resource.Reset();
}

uint64_t Dx12Texture::GetUiChannelTextureId(uint32_t channelIndex) const {
    if (m_hasChannelSwizzles && channelIndex < 3) {
        return m_channelSrvs[channelIndex].gpu.ptr;
    }
    return m_srv.gpu.ptr;
}

} // namespace caelum::rhi::dx12
