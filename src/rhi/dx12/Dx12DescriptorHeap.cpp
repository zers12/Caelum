#include "rhi/dx12/Dx12DescriptorHeap.h"
#include "core/Win32Result.h"
#include <cassert>
#include <stdexcept>

namespace caelum::rhi::dx12 {

void Dx12DescriptorHeap::Initialize(
    ID3D12Device* device,
    D3D12_DESCRIPTOR_HEAP_TYPE type,
    uint32_t capacity,
    bool shaderVisible) {
    m_capacity = capacity;
    m_nextIndex = 0;
    m_shaderVisible = shaderVisible;
    m_freeIndices.clear();
    m_allocated.assign(capacity, 0u);

    D3D12_DESCRIPTOR_HEAP_DESC desc = {};
    desc.Type = type;
    desc.NumDescriptors = capacity;
    desc.Flags = shaderVisible ? D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE : D3D12_DESCRIPTOR_HEAP_FLAG_NONE;

    core::ThrowIfFailed(device->CreateDescriptorHeap(&desc, IID_PPV_ARGS(&m_heap)), "CreateDescriptorHeap");
    m_descriptorSize = device->GetDescriptorHandleIncrementSize(type);
    m_cpuStart = m_heap->GetCPUDescriptorHandleForHeapStart();
    if (shaderVisible) {
        m_gpuStart = m_heap->GetGPUDescriptorHandleForHeapStart();
    }
}

void Dx12DescriptorHeap::Shutdown() {
    m_freeIndices.clear();
    m_allocated.clear();
    m_cpuStart = {};
    m_gpuStart = {};
    m_descriptorSize = 0;
    m_capacity = 0;
    m_nextIndex = 0;
    m_shaderVisible = false;
    m_heap.Reset();
}

Dx12DescriptorHandle Dx12DescriptorHeap::Allocate() {
    uint32_t index = UINT32_MAX;
    if (!m_freeIndices.empty()) {
        index = m_freeIndices.back();
        m_freeIndices.pop_back();
    } else if (m_nextIndex < m_capacity) {
        index = m_nextIndex++;
    } else {
        throw std::runtime_error("Dx12DescriptorHeap capacity exhausted");
    }

    m_allocated[index] = 1u;

    Dx12DescriptorHandle handle;
    handle.index = index;
    handle.cpu.ptr = m_cpuStart.ptr + static_cast<SIZE_T>(index) * m_descriptorSize;
    if (m_shaderVisible) {
        handle.gpu.ptr = m_gpuStart.ptr + static_cast<UINT64>(index) * m_descriptorSize;
    }
    return handle;
}

void Dx12DescriptorHeap::Free(uint32_t index) {
    if (index >= m_capacity) {
        return;
    }
    assert(m_allocated[index] != 0u && "Double-free detected in Dx12DescriptorHeap");
    if (m_allocated[index] == 0u) {
        return;
    }
    m_allocated[index] = 0u;
    m_freeIndices.push_back(index);
}

} // namespace caelum::rhi::dx12
