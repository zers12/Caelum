#pragma once

#include "rhi/ICommandContext.h"
#include <d3d12.h>
#include <wrl/client.h>

namespace caelum::rhi::dx12 {

class Dx12CommandContext final : public ICommandContext {
public:
    explicit Dx12CommandContext(ID3D12GraphicsCommandList* cmdList = nullptr);
    ~Dx12CommandContext() override = default;

    void Begin(ID3D12CommandAllocator* allocator, ID3D12DescriptorHeap* srvUavHeap);
    void End();
    void BindExternalCommandList(ID3D12GraphicsCommandList* cmdList, ID3D12DescriptorHeap* srvUavHeap);

    void Transition(ITexture& texture, ResourceState newState) override;
    void UavBarrier(const ITexture& texture) override;
    void DispatchCompute(const ComputeDispatchDesc& desc) override;
    void CopyTexture(ITexture& src, ITexture& dst) override;
    void CopyUploadBufferToTexture2D(
        const ITextureUploadBuffer& src,
        uint32_t frameSlot,
        ITexture& dst) override;

    void BeginSwapChainPass(ISwapChain& swapChain, const float clearColor[4]) override;
    void EndSwapChainPass(ISwapChain& swapChain) override;

    ID3D12GraphicsCommandList* GetNativeCommandList() const { return m_cmdList; }

private:
    ID3D12GraphicsCommandList* m_cmdList = nullptr;
    ID3D12RootSignature* m_boundComputeRootSig = nullptr;
    ID3D12PipelineState* m_boundPipelineState = nullptr;
};

} // namespace caelum::rhi::dx12
