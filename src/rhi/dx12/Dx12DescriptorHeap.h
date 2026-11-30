#pragma once

#include <d3d12.h>
#include <wrl/client.h>
#include <cstdint>
#include <vector>

namespace caelum::rhi::dx12 {

struct Dx12DescriptorHandle {
    D3D12_CPU_DESCRIPTOR_HANDLE cpu = {};
    D3D12_GPU_DESCRIPTOR_HANDLE gpu = {};
    uint32_t index = UINT32_MAX;

    bool IsValid() const { return index != UINT32_MAX; }
};

class Dx12DescriptorHeap {
public:
    Dx12DescriptorHeap() = default;
    ~Dx12DescriptorHeap() = default;

    Dx12DescriptorHeap(const Dx12DescriptorHeap&) = delete;
    Dx12DescriptorHeap& operator=(const Dx12DescriptorHeap&) = delete;

    void Initialize(ID3D12Device* device, D3D12_DESCRIPTOR_HEAP_TYPE type, uint32_t capacity, bool shaderVisible);
    void Shutdown();

    Dx12DescriptorHandle Allocate();
    void Free(uint32_t index);

    ID3D12DescriptorHeap* GetHeap() const { return m_heap.Get(); }

private:
    Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> m_heap;
    D3D12_CPU_DESCRIPTOR_HANDLE m_cpuStart = {};
    D3D12_GPU_DESCRIPTOR_HANDLE m_gpuStart = {};
    uint32_t m_descriptorSize = 0;
    uint32_t m_capacity = 0;
    uint32_t m_nextIndex = 0;
    bool m_shaderVisible = false;
    std::vector<uint32_t> m_freeIndices;
    std::vector<uint8_t> m_allocated;
};

} // namespace caelum::rhi::dx12
