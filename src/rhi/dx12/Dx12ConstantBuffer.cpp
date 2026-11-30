#include "rhi/dx12/Dx12ConstantBuffer.h"
#include "core/Win32Result.h"
#include <algorithm>
#include <cstring>

namespace caelum::rhi::dx12 {

Dx12ConstantBuffer::Dx12ConstantBuffer(ID3D12Device* device, size_t structSizeBytes, uint32_t frameSlots)
    : m_frameSlots(std::max(frameSlots, 1u)) {
    m_alignedSlotBytes = (std::max<size_t>(structSizeBytes, 1u) + 255u) & ~static_cast<size_t>(255u);
    const UINT64 totalBytes = static_cast<UINT64>(m_alignedSlotBytes) * m_frameSlots;

    D3D12_HEAP_PROPERTIES heapProps = {};
    heapProps.Type = D3D12_HEAP_TYPE_UPLOAD;

    D3D12_RESOURCE_DESC desc = {};
    desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    desc.Width = totalBytes;
    desc.Height = 1;
    desc.DepthOrArraySize = 1;
    desc.MipLevels = 1;
    desc.SampleDesc.Count = 1;
    desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;

    core::ThrowIfFailed(
        device->CreateCommittedResource(
            &heapProps,
            D3D12_HEAP_FLAG_NONE,
            &desc,
            D3D12_RESOURCE_STATE_GENERIC_READ,
            nullptr,
            IID_PPV_ARGS(&m_uploadBuffer)),
        "Dx12ConstantBuffer::CreateCommittedResource");

    D3D12_RANGE readRange = {0, 0};
    void* mapped = nullptr;
    core::ThrowIfFailed(m_uploadBuffer->Map(0, &readRange, &mapped), "Dx12ConstantBuffer::Map");
    m_mappedPtr = static_cast<uint8_t*>(mapped);
    std::memset(m_mappedPtr, 0, static_cast<size_t>(totalBytes));
}

Dx12ConstantBuffer::~Dx12ConstantBuffer() {
    if (m_uploadBuffer && m_mappedPtr != nullptr) {
        m_uploadBuffer->Unmap(0, nullptr);
        m_mappedPtr = nullptr;
    }
    m_uploadBuffer.Reset();
}

void Dx12ConstantBuffer::Update(uint32_t frameSlot, const void* data, size_t sizeBytes) {
    if (m_mappedPtr == nullptr || data == nullptr) {
        return;
    }
    const uint32_t slot = frameSlot % m_frameSlots;
    const size_t copyBytes = std::min(sizeBytes, m_alignedSlotBytes);
    std::memcpy(m_mappedPtr + slot * m_alignedSlotBytes, data, copyBytes);
}

D3D12_GPU_VIRTUAL_ADDRESS Dx12ConstantBuffer::GetGpuVirtualAddress(uint32_t frameSlot) const {
    const uint32_t slot = frameSlot % m_frameSlots;
    return m_uploadBuffer->GetGPUVirtualAddress() + static_cast<UINT64>(slot * m_alignedSlotBytes);
}

} // namespace caelum::rhi::dx12
