#pragma once

#include "rhi/ISwapChain.h"
#include "rhi/dx12/Dx12CommandQueue.h"
#include "rhi/dx12/Dx12DescriptorHeap.h"
#include <d3d12.h>
#include <dxgi1_6.h>
#include <wrl/client.h>
#include <cstdint>
#include <vector>

namespace caelum::rhi::dx12 {

class Dx12SwapChain final : public ISwapChain {
public:
    Dx12SwapChain(
        ID3D12Device* device,
        IDXGIFactory6* factory,
        Dx12CommandQueue& queue,
        Dx12DescriptorHeap& rtvHeap,
        const SwapChainDesc& desc);
    ~Dx12SwapChain() override;

    Dx12SwapChain(const Dx12SwapChain&) = delete;
    Dx12SwapChain& operator=(const Dx12SwapChain&) = delete;

    void Resize(uint32_t width, uint32_t height) override;
    uint32_t GetCurrentBackBufferIndex() const override;
    uint32_t GetBufferCount() const override { return m_bufferCount; }
    uint32_t GetWidth() const override { return m_width; }
    uint32_t GetHeight() const override { return m_height; }
    TextureFormat GetFormat() const override { return m_format; }

    bool CaptureLastPresentedRgba8(
        std::vector<uint8_t>& outRgba8,
        uint32_t& outWidth,
        uint32_t& outHeight) override;

    // DX12 backend internals
    void Present(bool vsync);
    ID3D12Resource* GetCurrentBackBuffer() const;
    D3D12_CPU_DESCRIPTOR_HANDLE GetCurrentRtv() const;
    uint64_t GetFrameFenceValue(uint32_t bufferIndex) const { return m_fenceValues[bufferIndex]; }
    void SetFrameFenceValue(uint32_t bufferIndex, uint64_t value) { m_fenceValues[bufferIndex] = value; }

private:
    void CreateRenderTargetViews();
    void ReleaseBackBuffers();

    ID3D12Device* m_device = nullptr;
    Dx12CommandQueue* m_queue = nullptr;
    Dx12DescriptorHeap* m_rtvHeap = nullptr;

    Microsoft::WRL::ComPtr<IDXGISwapChain3> m_swapChain;
    std::vector<Microsoft::WRL::ComPtr<ID3D12Resource>> m_backBuffers;
    std::vector<Dx12DescriptorHandle> m_rtvHandles;
    std::vector<uint64_t> m_fenceValues;

    uint32_t m_bufferCount = kDefaultFramesInFlight;
    uint32_t m_width = 0;
    uint32_t m_height = 0;
    TextureFormat m_format = TextureFormat::R8G8B8A8Unorm;
    uint32_t m_lastPresentedIndex = UINT32_MAX;
};

} // namespace caelum::rhi::dx12
