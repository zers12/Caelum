#pragma once

#include "rhi/IConstantBuffer.h"
#include <d3d12.h>
#include <wrl/client.h>
#include <cstddef>
#include <cstdint>

namespace caelum::rhi::dx12 {

class Dx12ConstantBuffer final : public IConstantBuffer {
public:
    Dx12ConstantBuffer(ID3D12Device* device, size_t structSizeBytes, uint32_t frameSlots);
    ~Dx12ConstantBuffer() override;

    Dx12ConstantBuffer(const Dx12ConstantBuffer&) = delete;
    Dx12ConstantBuffer& operator=(const Dx12ConstantBuffer&) = delete;

    void Update(uint32_t frameSlot, const void* data, size_t sizeBytes) override;
    uint32_t GetFrameSlotCount() const override { return m_frameSlots; }

    D3D12_GPU_VIRTUAL_ADDRESS GetGpuVirtualAddress(uint32_t frameSlot) const;

private:
    Microsoft::WRL::ComPtr<ID3D12Resource> m_uploadBuffer;
    uint8_t* m_mappedPtr = nullptr;
    size_t m_alignedSlotBytes = 256;
    uint32_t m_frameSlots = 1;
};

} // namespace caelum::rhi::dx12
