#pragma once

#include "rhi/ITextureUploadBuffer.h"
#include <d3d12.h>
#include <wrl/client.h>
#include <cstdint>

namespace caelum::rhi::dx12 {

class Dx12TextureUploadBuffer final : public ITextureUploadBuffer {
public:
    Dx12TextureUploadBuffer(
        ID3D12Device* device,
        uint32_t width,
        uint32_t height,
        TextureFormat format,
        uint32_t frameSlots);
    ~Dx12TextureUploadBuffer() override;

    Dx12TextureUploadBuffer(const Dx12TextureUploadBuffer&) = delete;
    Dx12TextureUploadBuffer& operator=(const Dx12TextureUploadBuffer&) = delete;

    void UpdateData(uint32_t frameSlot, const void* data, size_t sizeBytes) override;
    uint32_t GetWidth() const override { return m_width; }
    uint32_t GetHeight() const override { return m_height; }
    TextureFormat GetFormat() const override { return m_format; }

    ID3D12Resource* GetResource() const { return m_uploadBuffer.Get(); }
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT GetFootprint(uint32_t frameSlot) const;

private:
    Microsoft::WRL::ComPtr<ID3D12Resource> m_uploadBuffer;
    uint8_t* m_mappedPtr = nullptr;
    uint32_t m_width = 0;
    uint32_t m_height = 0;
    TextureFormat m_format = TextureFormat::Unknown;
    uint32_t m_rowBytes = 0;
    UINT64 m_rowPitchBytes = 256;
    UINT64 m_slotSizeBytes = 256;
    uint32_t m_frameSlots = 1;
};

} // namespace caelum::rhi::dx12
