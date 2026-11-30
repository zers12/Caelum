#include "rhi/dx12/Dx12CommandContext.h"
#include "core/Win32Result.h"
#include "rhi/dx12/Dx12ComputePipeline.h"
#include "rhi/dx12/Dx12ConstantBuffer.h"
#include "rhi/dx12/Dx12FormatUtils.h"
#include "rhi/dx12/Dx12SwapChain.h"
#include "rhi/dx12/Dx12Texture.h"
#include "rhi/dx12/Dx12TextureUploadBuffer.h"

namespace caelum::rhi::dx12 {

Dx12CommandContext::Dx12CommandContext(ID3D12GraphicsCommandList* cmdList)
    : m_cmdList(cmdList) {}

void Dx12CommandContext::Begin(ID3D12CommandAllocator* allocator, ID3D12DescriptorHeap* srvUavHeap) {
    core::ThrowIfFailed(allocator->Reset(), "CommandAllocator::Reset");
    core::ThrowIfFailed(m_cmdList->Reset(allocator, nullptr), "CommandList::Reset");
    m_boundComputeRootSig = nullptr;
    m_boundPipelineState = nullptr;
    if (srvUavHeap != nullptr) {
        ID3D12DescriptorHeap* heaps[] = {srvUavHeap};
        m_cmdList->SetDescriptorHeaps(1, heaps);
    }
}

void Dx12CommandContext::End() {
    core::ThrowIfFailed(m_cmdList->Close(), "CommandList::Close");
}

void Dx12CommandContext::BindExternalCommandList(ID3D12GraphicsCommandList* cmdList, ID3D12DescriptorHeap* srvUavHeap) {
    m_cmdList = cmdList;
    m_boundComputeRootSig = nullptr;
    m_boundPipelineState = nullptr;
    if (m_cmdList != nullptr && srvUavHeap != nullptr) {
        ID3D12DescriptorHeap* heaps[] = {srvUavHeap};
        m_cmdList->SetDescriptorHeaps(1, heaps);
    }
}

void Dx12CommandContext::Transition(ITexture& texture, ResourceState newState) {
    auto& dxTex = static_cast<Dx12Texture&>(texture);
    if (dxTex.GetResource() == nullptr || dxTex.GetState() == newState) {
        return;
    }

    D3D12_RESOURCE_BARRIER barrier = {};
    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Transition.pResource = dxTex.GetResource();
    barrier.Transition.StateBefore = ToD3D12State(dxTex.GetState());
    barrier.Transition.StateAfter = ToD3D12State(newState);
    barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    m_cmdList->ResourceBarrier(1, &barrier);
    dxTex.SetState(newState);
}

void Dx12CommandContext::UavBarrier(const ITexture& texture) {
    const auto& dxTex = static_cast<const Dx12Texture&>(texture);
    if (dxTex.GetResource() == nullptr) {
        return;
    }

    D3D12_RESOURCE_BARRIER barrier = {};
    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_UAV;
    barrier.UAV.pResource = dxTex.GetResource();
    m_cmdList->ResourceBarrier(1, &barrier);
}

void Dx12CommandContext::DispatchCompute(const ComputeDispatchDesc& desc) {
    if (desc.pipeline == nullptr) {
        return;
    }

    const auto* dxPipe = static_cast<const Dx12ComputePipeline*>(desc.pipeline);
    ID3D12RootSignature* rootSig = dxPipe->GetRootSignature();
    ID3D12PipelineState* pso = dxPipe->GetPipelineState();

    if (m_boundComputeRootSig != rootSig) {
        m_cmdList->SetComputeRootSignature(rootSig);
        m_boundComputeRootSig = rootSig;
    }
    if (m_boundPipelineState != pso) {
        m_cmdList->SetPipelineState(pso);
        m_boundPipelineState = pso;
    }

    if (desc.constantBuffer != nullptr) {
        const auto* dxCb = static_cast<const Dx12ConstantBuffer*>(desc.constantBuffer);
        m_cmdList->SetComputeRootConstantBufferView(
            Dx12ComputePipeline::kRootSlotCbv0,
            dxCb->GetGpuVirtualAddress(desc.constantBufferSlot));
    }

    for (uint32_t i = 0; i < kMaxComputeSrvSlots; ++i) {
        if (desc.srvs[i] != nullptr) {
            const auto* dxTex = static_cast<const Dx12Texture*>(desc.srvs[i]);
            m_cmdList->SetComputeRootDescriptorTable(
                Dx12ComputePipeline::kRootSlotSrvBase + i,
                dxTex->GetSrv().gpu);
        }
    }

    for (uint32_t i = 0; i < kMaxComputeUavSlots; ++i) {
        if (desc.uavs[i] != nullptr) {
            const auto* dxTex = static_cast<const Dx12Texture*>(desc.uavs[i]);
            m_cmdList->SetComputeRootDescriptorTable(
                Dx12ComputePipeline::kRootSlotUavBase + i,
                dxTex->GetUav().gpu);
        }
    }

    m_cmdList->Dispatch(desc.groupCountX, desc.groupCountY, desc.groupCountZ);
}

void Dx12CommandContext::CopyTexture(ITexture& src, ITexture& dst) {
    auto& dxSrc = static_cast<Dx12Texture&>(src);
    auto& dxDst = static_cast<Dx12Texture&>(dst);
    m_cmdList->CopyResource(dxDst.GetResource(), dxSrc.GetResource());
}

void Dx12CommandContext::CopyUploadBufferToTexture2D(
    const ITextureUploadBuffer& src,
    uint32_t frameSlot,
    ITexture& dst) {
    const auto& dxSrc = static_cast<const Dx12TextureUploadBuffer&>(src);
    auto& dxDst = static_cast<Dx12Texture&>(dst);

    D3D12_TEXTURE_COPY_LOCATION srcLoc = {};
    srcLoc.pResource = dxSrc.GetResource();
    srcLoc.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    srcLoc.PlacedFootprint = dxSrc.GetFootprint(frameSlot);

    D3D12_TEXTURE_COPY_LOCATION dstLoc = {};
    dstLoc.pResource = dxDst.GetResource();
    dstLoc.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    dstLoc.SubresourceIndex = 0;

    m_cmdList->CopyTextureRegion(&dstLoc, 0, 0, 0, &srcLoc, nullptr);
}

void Dx12CommandContext::BeginSwapChainPass(ISwapChain& swapChain, const float clearColor[4]) {
    auto& dxSc = static_cast<Dx12SwapChain&>(swapChain);
    ID3D12Resource* backBuffer = dxSc.GetCurrentBackBuffer();

    D3D12_RESOURCE_BARRIER toRtv = {};
    toRtv.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    toRtv.Transition.pResource = backBuffer;
    toRtv.Transition.StateBefore = D3D12_RESOURCE_STATE_PRESENT;
    toRtv.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
    toRtv.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    m_cmdList->ResourceBarrier(1, &toRtv);

    const D3D12_CPU_DESCRIPTOR_HANDLE rtv = dxSc.GetCurrentRtv();
    m_cmdList->OMSetRenderTargets(1, &rtv, FALSE, nullptr);
    m_cmdList->ClearRenderTargetView(rtv, clearColor, 0, nullptr);
}

void Dx12CommandContext::EndSwapChainPass(ISwapChain& swapChain) {
    auto& dxSc = static_cast<Dx12SwapChain&>(swapChain);
    ID3D12Resource* backBuffer = dxSc.GetCurrentBackBuffer();

    D3D12_RESOURCE_BARRIER toPresent = {};
    toPresent.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    toPresent.Transition.pResource = backBuffer;
    toPresent.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
    toPresent.Transition.StateAfter = D3D12_RESOURCE_STATE_PRESENT;
    toPresent.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    m_cmdList->ResourceBarrier(1, &toPresent);
}

} // namespace caelum::rhi::dx12
