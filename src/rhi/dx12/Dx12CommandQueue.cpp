#include "rhi/dx12/Dx12CommandQueue.h"
#include "core/Win32Result.h"

namespace caelum::rhi::dx12 {

Dx12CommandQueue::~Dx12CommandQueue() {
    Shutdown();
}

void Dx12CommandQueue::Initialize(ID3D12Device* device, D3D12_COMMAND_LIST_TYPE type) {
    D3D12_COMMAND_QUEUE_DESC desc = {};
    desc.Type = type;
    desc.Flags = D3D12_COMMAND_QUEUE_FLAG_NONE;
    core::ThrowIfFailed(device->CreateCommandQueue(&desc, IID_PPV_ARGS(&m_queue)), "CreateCommandQueue");
    core::ThrowIfFailed(device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&m_fence)), "CreateFence");

    m_fenceEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (m_fenceEvent == nullptr) {
        core::ThrowIfFailed(HRESULT_FROM_WIN32(GetLastError()), "CreateEventW");
    }
    m_nextFenceValue = 1;
}

void Dx12CommandQueue::Shutdown() {
    if (m_queue && m_fence && m_fenceEvent != nullptr) {
        WaitIdle();
    }
    if (m_fenceEvent != nullptr) {
        CloseHandle(m_fenceEvent);
        m_fenceEvent = nullptr;
    }
    m_fence.Reset();
    m_queue.Reset();
}

uint64_t Dx12CommandQueue::Signal() {
    const uint64_t value = m_nextFenceValue++;
    core::ThrowIfFailed(m_queue->Signal(m_fence.Get(), value), "CommandQueue::Signal");
    return value;
}

void Dx12CommandQueue::WaitForFenceValue(uint64_t fenceValue) {
    if (m_fence->GetCompletedValue() < fenceValue) {
        core::ThrowIfFailed(m_fence->SetEventOnCompletion(fenceValue, m_fenceEvent), "Fence::SetEventOnCompletion");
        WaitForSingleObject(m_fenceEvent, INFINITE);
    }
}

void Dx12CommandQueue::WaitIdle() {
    if (!m_queue || !m_fence) {
        return;
    }
    const uint64_t value = Signal();
    WaitForFenceValue(value);
}

} // namespace caelum::rhi::dx12
