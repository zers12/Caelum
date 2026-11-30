#pragma once

#include "rhi/RhiTypes.h"
#include <array>
#include <cstdint>

namespace caelum::rhi {

class IComputePipeline;
class IConstantBuffer;
class ISwapChain;
class ITexture;
class ITextureUploadBuffer;

struct ComputeDispatchDesc {
    const IComputePipeline* pipeline = nullptr;
    const IConstantBuffer* constantBuffer = nullptr;
    uint32_t constantBufferSlot = 0;
    std::array<const ITexture*, kMaxComputeSrvSlots> srvs = {};
    std::array<const ITexture*, kMaxComputeUavSlots> uavs = {};
    uint32_t groupCountX = 1;
    uint32_t groupCountY = 1;
    uint32_t groupCountZ = 1;
};

class ICommandContext {
public:
    virtual ~ICommandContext() = default;

    virtual void Transition(ITexture& texture, ResourceState newState) = 0;
    virtual void UavBarrier(const ITexture& texture) = 0;
    virtual void DispatchCompute(const ComputeDispatchDesc& desc) = 0;
    virtual void CopyTexture(ITexture& src, ITexture& dst) = 0;
    virtual void CopyUploadBufferToTexture2D(
        const ITextureUploadBuffer& src,
        uint32_t frameSlot,
        ITexture& dst) = 0;

    virtual void BeginSwapChainPass(ISwapChain& swapChain, const float clearColor[4]) = 0;
    virtual void EndSwapChainPass(ISwapChain& swapChain) = 0;
};

} // namespace caelum::rhi
