#pragma once

#include "rhi/ITexture.h"
#include "rhi/dx12/Dx12DescriptorHeap.h"
#include <d3d12.h>
#include <wrl/client.h>
#include <array>
#include <cstdint>

namespace caelum::rhi::dx12 {

class Dx12Texture final : public ITexture {
public:
    Dx12Texture(ID3D12Device* device, Dx12DescriptorHeap& srvUavHeap, const TextureDesc& desc);
    ~Dx12Texture() override;

    Dx12Texture(const Dx12Texture&) = delete;
    Dx12Texture& operator=(const Dx12Texture&) = delete;

    TextureDimension GetDimension() const override { return m_dimension; }
    uint32_t GetWidth() const override { return m_width; }
    uint32_t GetHeight() const override { return m_height; }
    uint32_t GetDepth() const override { return m_depth; }
    uint32_t GetMipLevels() const override { return m_mipLevels; }
    TextureFormat GetFormat() const override { return m_format; }
    ResourceState GetState() const override { return m_state; }

    uint64_t GetUiTextureId() const override { return m_srv.gpu.ptr; }
    uint64_t GetUiChannelTextureId(uint32_t channelIndex) const override;

    // DX12 backend internals
    ID3D12Resource* GetResource() const { return m_resource.Get(); }
    const Dx12DescriptorHandle& GetSrv() const { return m_srv; }
    const Dx12DescriptorHandle& GetUav() const { return m_uav; }
    void SetState(ResourceState state) { m_state = state; }

private:
    Dx12DescriptorHeap* m_srvUavHeap = nullptr;
    Microsoft::WRL::ComPtr<ID3D12Resource> m_resource;
    Dx12DescriptorHandle m_srv{};
    Dx12DescriptorHandle m_uav{};
    std::array<Dx12DescriptorHandle, 3> m_channelSrvs{};

    TextureDimension m_dimension = TextureDimension::Texture2D;
    uint32_t m_width = 0;
    uint32_t m_height = 0;
    uint32_t m_depth = 1;
    uint32_t m_mipLevels = 1;
    TextureFormat m_format = TextureFormat::Unknown;
    ResourceState m_state = ResourceState::Common;
    bool m_hasChannelSwizzles = false;
};

} // namespace caelum::rhi::dx12
