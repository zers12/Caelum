#include "rhi/dx12/Dx12TextureUploadBuffer.h"
#include "core/Win32Result.h"
#include "rhi/dx12/Dx12FormatUtils.h"
#include <algorithm>
#include <cstring>

namespace caelum::rhi::dx12 {

Dx12TextureUploadBuffer::Dx12TextureUploadBuffer(
    ID3D12Device* device,
    uint32_t width,
    uint32_t height,
    TextureFormat format,
    uint32_t frameSlots)
    : m_width(std::max(width, 1u)),
      m_height(std::max(height, 1u)),
      m_format(format),
      m_frameSlots(std::max(frameSlots, 1u)) {
    const uint32_t bpp = GetFormatBytesPerPixel(m_format);
    m_rowBytes = m_width * bpp;
    m_rowPitchBytes = (static_cast<UINT64>(m_rowBytes) + D3D12_TEXTURE_DATA_PITCH_ALIGNMENT - 1) &
                      ~static_cast<UINT64>(D3D12_TEXTURE_DATA_PITCH_ALIGNMENT - 1);
    const UINT64 rawSlotSize = m_rowPitchBytes * m_height;
    m_slotSizeBytes = (rawSlotSize + D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT - 1) &
                      ~static_cast<UINT64>(D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT - 1);

    const UINT64 totalBytes = m_slotSizeBytes * m_frameSlots;

    D3D12_HEAP_PROPERTIES uploadHeap = {};
    uploadHeap.Type = D3D12_HEAP_TYPE_UPLOAD;

    D3D12_RESOURCE_DESC bufDesc = {};
    bufDesc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    bufDesc.Width = totalBytes;
    bufDesc.Height = 1;
    bufDesc.DepthOrArraySize = 1;
    bufDesc.MipLevels = 1;
    bufDesc.SampleDesc.Count = 1;
    bufDesc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;

    core::ThrowIfFailed(
        device->CreateCommittedResource(
            &uploadHeap,
            D3D12_HEAP_FLAG_NONE,
            &bufDesc,
            D3D12_RESOURCE_STATE_GENERIC_READ,
            nullptr,
            IID_PPV_ARGS(&m_uploadBuffer)),
        "Dx12TextureUploadBuffer::CreateCommittedResource");

    D3D12_RANGE readRange = {0, 0};
    void* mapped = nullptr;
    core::ThrowIfFailed(m_uploadBuffer->Map(0, &readRange, &mapped), "Dx12TextureUploadBuffer::Map");
    m_mappedPtr = static_cast<uint8_t*>(mapped);
}

Dx12TextureUploadBuffer::~Dx12TextureUploadBuffer() {
    if (m_uploadBuffer && m_mappedPtr != nullptr) {
        m_uploadBuffer->Unmap(0, nullptr);
        m_mappedPtr = nullptr;
    }
    m_uploadBuffer.Reset();
}

void Dx12TextureUploadBuffer::UpdateData(uint32_t frameSlot, const void* data, size_t sizeBytes) {
    if (m_mappedPtr == nullptr || data == nullptr || m_rowBytes == 0) {
        return;
    }
    const uint32_t slot = frameSlot % m_frameSlots;
    uint8_t* dstBase = m_mappedPtr + slot * m_slotSizeBytes;
    const auto* srcBase = static_cast<const uint8_t*>(data);

    size_t remaining = sizeBytes;
    for (uint32_t y = 0; y < m_height && remaining > 0; ++y) {
        const size_t toCopy = std::min<size_t>(remaining, m_rowBytes);
        std::memcpy(dstBase + y * m_rowPitchBytes, srcBase + y * m_rowBytes, toCopy);
        remaining -= toCopy;
    }
}

D3D12_PLACED_SUBRESOURCE_FOOTPRINT Dx12TextureUploadBuffer::GetFootprint(uint32_t frameSlot) const {
    const uint32_t slot = frameSlot % m_frameSlots;
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT fp = {};
    fp.Offset = slot * m_slotSizeBytes;
    fp.Footprint.Format = ToDxgiFormat(m_format);
    fp.Footprint.Width = m_width;
    fp.Footprint.Height = m_height;
    fp.Footprint.Depth = 1;
    fp.Footprint.RowPitch = static_cast<UINT>(m_rowPitchBytes);
    return fp;
}

} // namespace caelum::rhi::dx12
