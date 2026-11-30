#pragma once

#include "rhi/IDevice.h"
#include "rhi/dx12/Dx12CommandContext.h"
#include "rhi/dx12/Dx12CommandQueue.h"
#include "rhi/dx12/Dx12DescriptorHeap.h"
#include <d3d12.h>
#include <dxgi1_6.h>
#include <wrl/client.h>
#include <array>
#include <string>

namespace caelum::rhi::dx12 {

class Dx12Device final : public IDevice {
public:
    Dx12Device();
    ~Dx12Device() override;

    Dx12Device(const Dx12Device&) = delete;
    Dx12Device& operator=(const Dx12Device&) = delete;

    BackendType GetBackendType() const override { return BackendType::D3D12; }
    const std::string& GetAdapterNameUtf8() const override { return m_adapterNameUtf8; }
    shader::ShaderTargetFormat GetPreferredShaderFormat() const override { return shader::ShaderTargetFormat::Dxil; }
    void WaitIdle() override;

    std::unique_ptr<ISwapChain> CreateSwapChain(const SwapChainDesc& desc) override;
    std::unique_ptr<ITexture> CreateTexture(const TextureDesc& desc) override;
    std::unique_ptr<IConstantBuffer> CreateConstantBuffer(size_t structSizeBytes, uint32_t frameSlots) override;
    std::unique_ptr<ITextureUploadBuffer> CreateTextureUploadBuffer(
        uint32_t width,
        uint32_t height,
        TextureFormat format,
        uint32_t frameSlots) override;
    std::unique_ptr<IComputePipeline> CreateComputePipeline(const std::vector<uint8_t>& bytecode) override;
    std::unique_ptr<IGpuProfiler> CreateGpuProfiler() override;
    std::unique_ptr<IImGuiBackend> CreateImGuiBackend(
        void* nativeWindowHandle,
        const ISwapChain& swapChain) override;

    ICommandContext& BeginFrame(ISwapChain& swapChain) override;
    void SubmitAndPresent(ISwapChain& swapChain, bool vsync) override;

    void ExecuteImmediate(const std::function<void(ICommandContext&)>& recordFn) override;
    bool ReadbackTexture3D(ITexture& texture, std::vector<uint8_t>& outContiguousData) override;

private:
    Microsoft::WRL::ComPtr<IDXGIFactory6> m_factory;
    Microsoft::WRL::ComPtr<IDXGIAdapter1> m_adapter;
    Microsoft::WRL::ComPtr<ID3D12Device> m_device;
    std::string m_adapterNameUtf8;

    Dx12CommandQueue m_queue;
    Dx12DescriptorHeap m_rtvHeap;
    Dx12DescriptorHeap m_srvHeap;
    Microsoft::WRL::ComPtr<ID3D12RootSignature> m_sharedComputeRootSig;

    std::array<Microsoft::WRL::ComPtr<ID3D12CommandAllocator>, kDefaultFramesInFlight> m_frameAllocators;
    Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList> m_frameCommandList;
    Dx12CommandContext m_frameContext;
};

std::unique_ptr<IDevice> CreateDx12Device();

} // namespace caelum::rhi::dx12
