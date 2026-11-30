#pragma once

#include "rhi/RhiTypes.h"
#include "shader/IShaderCompiler.h"
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace caelum::rhi {

class ICommandContext;
class IComputePipeline;
class IConstantBuffer;
class IGpuProfiler;
class IImGuiBackend;
class ISwapChain;
class ITexture;
class ITextureUploadBuffer;

class IDevice {
public:
    virtual ~IDevice() = default;

    virtual BackendType GetBackendType() const = 0;
    virtual const std::string& GetAdapterNameUtf8() const = 0;
    virtual shader::ShaderTargetFormat GetPreferredShaderFormat() const = 0;
    virtual void WaitIdle() = 0;

    virtual std::unique_ptr<ISwapChain> CreateSwapChain(const SwapChainDesc& desc) = 0;
    virtual std::unique_ptr<ITexture> CreateTexture(const TextureDesc& desc) = 0;
    virtual std::unique_ptr<IConstantBuffer> CreateConstantBuffer(
        size_t structSizeBytes,
        uint32_t frameSlots = kDefaultFramesInFlight) = 0;
    virtual std::unique_ptr<ITextureUploadBuffer> CreateTextureUploadBuffer(
        uint32_t width,
        uint32_t height,
        TextureFormat format,
        uint32_t frameSlots = kDefaultFramesInFlight) = 0;
    virtual std::unique_ptr<IComputePipeline> CreateComputePipeline(const std::vector<uint8_t>& bytecode) = 0;
    virtual std::unique_ptr<IGpuProfiler> CreateGpuProfiler() = 0;
    virtual std::unique_ptr<IImGuiBackend> CreateImGuiBackend(
        void* nativeWindowHandle,
        const ISwapChain& swapChain) = 0;

    // Frame command recording lifecycle (waits on in-flight fence for current back buffer).
    virtual ICommandContext& BeginFrame(ISwapChain& swapChain) = 0;
    virtual void SubmitAndPresent(ISwapChain& swapChain, bool vsync = true) = 0;

    // Synchronous one-shot execution for offline tasks (e.g. baking).
    virtual void ExecuteImmediate(const std::function<void(ICommandContext&)>& recordFn) = 0;

    // Synchronously reads back a 3D texture into tightly packed contiguous Z-slices.
    virtual bool ReadbackTexture3D(ITexture& texture, std::vector<uint8_t>& outContiguousData) = 0;
};

} // namespace caelum::rhi
