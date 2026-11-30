#pragma once

#include <d3d12.h>
#include <wrl/client.h>
#include <cstdint>

namespace caelum::rhi::dx12 {

class Dx12CommandQueue {
public:
    Dx12CommandQueue() = default;
    ~Dx12CommandQueue();

    Dx12CommandQueue(const Dx12CommandQueue&) = delete;
    Dx12CommandQueue& operator=(const Dx12CommandQueue&) = delete;

    void Initialize(ID3D12Device* device, D3D12_COMMAND_LIST_TYPE type = D3D12_COMMAND_LIST_TYPE_DIRECT);
    void Shutdown();

    uint64_t Signal();
    void WaitForFenceValue(uint64_t fenceValue);
    void WaitIdle();

    ID3D12CommandQueue* GetQueue() const { return m_queue.Get(); }

private:
    Microsoft::WRL::ComPtr<ID3D12CommandQueue> m_queue;
    Microsoft::WRL::ComPtr<ID3D12Fence> m_fence;
    HANDLE m_fenceEvent = nullptr;
    uint64_t m_nextFenceValue = 1;
};

} // namespace caelum::rhi::dx12
