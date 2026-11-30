#include "rhi/dx12/Dx12Device.h"
#include "core/StringUtils.h"
#include "core/Win32Result.h"
#include "rhi/dx12/Dx12ComputePipeline.h"
#include "rhi/dx12/Dx12ConstantBuffer.h"
#include "rhi/dx12/Dx12FormatUtils.h"
#include "rhi/dx12/Dx12GpuProfiler.h"
#include "rhi/dx12/Dx12ImGuiBackend.h"
#include "rhi/dx12/Dx12SwapChain.h"
#include "rhi/dx12/Dx12Texture.h"
#include "rhi/dx12/Dx12TextureUploadBuffer.h"
#include <cstring>

namespace caelum::rhi::dx12 {

Dx12Device::Dx12Device() {
    UINT dxgiFactoryFlags = 0;

#if defined(_DEBUG)
    Microsoft::WRL::ComPtr<ID3D12Debug> debugController;
    if (SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&debugController)))) {
        debugController->EnableDebugLayer();
        dxgiFactoryFlags |= DXGI_CREATE_FACTORY_DEBUG;
    }
#endif

    core::ThrowIfFailed(CreateDXGIFactory2(dxgiFactoryFlags, IID_PPV_ARGS(&m_factory)), "CreateDXGIFactory2");

    std::wstring adapterNameWide;
    for (UINT adapterIndex = 0;
         SUCCEEDED(m_factory->EnumAdapterByGpuPreference(
             adapterIndex, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, IID_PPV_ARGS(&m_adapter)));
         ++adapterIndex) {
        DXGI_ADAPTER_DESC1 desc = {};
        m_adapter->GetDesc1(&desc);
        if ((desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) != 0) {
            continue;
        }
        if (SUCCEEDED(D3D12CreateDevice(m_adapter.Get(), D3D_FEATURE_LEVEL_12_0, IID_PPV_ARGS(&m_device)))) {
            adapterNameWide = desc.Description;
            break;
        }
        m_adapter.Reset();
    }

    if (!m_device) {
        core::ThrowIfFailed(m_factory->EnumWarpAdapter(IID_PPV_ARGS(&m_adapter)), "EnumWarpAdapter");
        DXGI_ADAPTER_DESC1 desc = {};
        m_adapter->GetDesc1(&desc);
        adapterNameWide = desc.Description;
        core::ThrowIfFailed(
            D3D12CreateDevice(m_adapter.Get(), D3D_FEATURE_LEVEL_12_0, IID_PPV_ARGS(&m_device)),
            "D3D12CreateDevice(WARP)");
    }

    m_adapterNameUtf8 = core::WideToUtf8(adapterNameWide);

#if defined(_DEBUG)
    Microsoft::WRL::ComPtr<ID3D12InfoQueue> infoQueue;
    if (SUCCEEDED(m_device.As(&infoQueue))) {
        infoQueue->SetBreakOnSeverity(D3D12_MESSAGE_SEVERITY_CORRUPTION, TRUE);
        infoQueue->SetBreakOnSeverity(D3D12_MESSAGE_SEVERITY_ERROR, TRUE);
    }
#endif

    m_queue.Initialize(m_device.Get(), D3D12_COMMAND_LIST_TYPE_DIRECT);
    m_rtvHeap.Initialize(m_device.Get(), D3D12_DESCRIPTOR_HEAP_TYPE_RTV, 32, false);
    m_srvHeap.Initialize(m_device.Get(), D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, 512, true);
    m_sharedComputeRootSig = Dx12ComputePipeline::CreateStandardRootSignature(m_device.Get());

    for (auto& alloc : m_frameAllocators) {
        core::ThrowIfFailed(
            m_device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&alloc)),
            "CreateCommandAllocator");
    }

    core::ThrowIfFailed(
        m_device->CreateCommandList(
            0, D3D12_COMMAND_LIST_TYPE_DIRECT, m_frameAllocators[0].Get(), nullptr, IID_PPV_ARGS(&m_frameCommandList)),
        "CreateCommandList");
    core::ThrowIfFailed(m_frameCommandList->Close(), "Initial CommandList::Close");
    m_frameContext = Dx12CommandContext(m_frameCommandList.Get());
}

Dx12Device::~Dx12Device() {
    WaitIdle();
    m_frameCommandList.Reset();
    for (auto& alloc : m_frameAllocators) {
        alloc.Reset();
    }
    m_sharedComputeRootSig.Reset();
    m_srvHeap.Shutdown();
    m_rtvHeap.Shutdown();
    m_queue.Shutdown();
    m_device.Reset();
    m_adapter.Reset();
    m_factory.Reset();
}

void Dx12Device::WaitIdle() {
    m_queue.WaitIdle();
}

std::unique_ptr<ISwapChain> Dx12Device::CreateSwapChain(const SwapChainDesc& desc) {
    return std::make_unique<Dx12SwapChain>(m_device.Get(), m_factory.Get(), m_queue, m_rtvHeap, desc);
}

std::unique_ptr<ITexture> Dx12Device::CreateTexture(const TextureDesc& desc) {
    return std::make_unique<Dx12Texture>(m_device.Get(), m_srvHeap, desc);
}

std::unique_ptr<IConstantBuffer> Dx12Device::CreateConstantBuffer(size_t structSizeBytes, uint32_t frameSlots) {
    return std::make_unique<Dx12ConstantBuffer>(m_device.Get(), structSizeBytes, frameSlots);
}

std::unique_ptr<ITextureUploadBuffer> Dx12Device::CreateTextureUploadBuffer(
    uint32_t width,
    uint32_t height,
    TextureFormat format,
    uint32_t frameSlots) {
    return std::make_unique<Dx12TextureUploadBuffer>(m_device.Get(), width, height, format, frameSlots);
}

std::unique_ptr<IComputePipeline> Dx12Device::CreateComputePipeline(const std::vector<uint8_t>& bytecode) {
    return std::make_unique<Dx12ComputePipeline>(m_device.Get(), m_sharedComputeRootSig.Get(), bytecode);
}

std::unique_ptr<IGpuProfiler> Dx12Device::CreateGpuProfiler() {
    return std::make_unique<Dx12GpuProfiler>(m_device.Get(), m_queue.GetQueue());
}

std::unique_ptr<IImGuiBackend> Dx12Device::CreateImGuiBackend(void*, const ISwapChain& swapChain) {
    return std::make_unique<Dx12ImGuiBackend>(
        m_device.Get(),
        m_queue.GetQueue(),
        m_srvHeap,
        swapChain.GetBufferCount(),
        swapChain.GetFormat());
}

ICommandContext& Dx12Device::BeginFrame(ISwapChain& swapChain) {
    auto& dxSc = static_cast<Dx12SwapChain&>(swapChain);
    const uint32_t backBufferIndex = dxSc.GetCurrentBackBufferIndex();
    m_queue.WaitForFenceValue(dxSc.GetFrameFenceValue(backBufferIndex));

    ID3D12CommandAllocator* alloc = m_frameAllocators[backBufferIndex % m_frameAllocators.size()].Get();
    m_frameContext.Begin(alloc, m_srvHeap.GetHeap());
    return m_frameContext;
}

void Dx12Device::SubmitAndPresent(ISwapChain& swapChain, bool vsync) {
    auto& dxSc = static_cast<Dx12SwapChain&>(swapChain);
    const uint32_t backBufferIndex = dxSc.GetCurrentBackBufferIndex();

    m_frameContext.End();
    ID3D12CommandList* lists[] = {m_frameCommandList.Get()};
    m_queue.GetQueue()->ExecuteCommandLists(1, lists);

    dxSc.Present(vsync);
    dxSc.SetFrameFenceValue(backBufferIndex, m_queue.Signal());
}

void Dx12Device::ExecuteImmediate(const std::function<void(ICommandContext&)>& recordFn) {
    if (!recordFn) {
        return;
    }

    m_queue.WaitIdle();

    Microsoft::WRL::ComPtr<ID3D12CommandAllocator> cmdAlloc;
    Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList> cmdList;
    core::ThrowIfFailed(
        m_device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&cmdAlloc)),
        "ExecuteImmediate::CreateCommandAllocator");
    core::ThrowIfFailed(
        m_device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, cmdAlloc.Get(), nullptr, IID_PPV_ARGS(&cmdList)),
        "ExecuteImmediate::CreateCommandList");

    Dx12CommandContext immediateCtx;
    immediateCtx.BindExternalCommandList(cmdList.Get(), m_srvHeap.GetHeap());
    recordFn(immediateCtx);

    core::ThrowIfFailed(cmdList->Close(), "ExecuteImmediate::Close");
    ID3D12CommandList* execLists[] = {cmdList.Get()};
    m_queue.GetQueue()->ExecuteCommandLists(1, execLists);
    m_queue.WaitIdle();
}

bool Dx12Device::ReadbackTexture3D(ITexture& texture, std::vector<uint8_t>& outContiguousData) {
    if (texture.GetDimension() != TextureDimension::Texture3D) {
        return false;
    }

    auto& dxTex = static_cast<Dx12Texture&>(texture);
    if (dxTex.GetResource() == nullptr) {
        return false;
    }

    const uint32_t resX = dxTex.GetWidth();
    const uint32_t resY = dxTex.GetHeight();
    const uint32_t resZ = dxTex.GetDepth();
    const uint32_t bpp = GetFormatBytesPerPixel(dxTex.GetFormat());
    if (resX == 0 || resY == 0 || resZ == 0 || bpp == 0) {
        return false;
    }

    m_queue.WaitIdle();

    D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint = {};
    UINT numRows = 0;
    UINT64 rowSizeInBytes = 0;
    UINT64 totalReadbackBytes = 0;
    const D3D12_RESOURCE_DESC volDesc = dxTex.GetResource()->GetDesc();
    m_device->GetCopyableFootprints(&volDesc, 0, 1, 0, &footprint, &numRows, &rowSizeInBytes, &totalReadbackBytes);

    D3D12_HEAP_PROPERTIES rbHeap = {};
    rbHeap.Type = D3D12_HEAP_TYPE_READBACK;
    D3D12_RESOURCE_DESC rbDesc = {};
    rbDesc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    rbDesc.Width = totalReadbackBytes;
    rbDesc.Height = 1;
    rbDesc.DepthOrArraySize = 1;
    rbDesc.MipLevels = 1;
    rbDesc.SampleDesc.Count = 1;
    rbDesc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;

    Microsoft::WRL::ComPtr<ID3D12Resource> readbackBuffer;
    core::ThrowIfFailed(
        m_device->CreateCommittedResource(
            &rbHeap,
            D3D12_HEAP_FLAG_NONE,
            &rbDesc,
            D3D12_RESOURCE_STATE_COPY_DEST,
            nullptr,
            IID_PPV_ARGS(&readbackBuffer)),
        "ReadbackTexture3D::CreateReadbackBuffer");

    Microsoft::WRL::ComPtr<ID3D12CommandAllocator> cmdAlloc;
    Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList> cmdList;
    core::ThrowIfFailed(
        m_device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&cmdAlloc)),
        "ReadbackTexture3D::CreateAllocator");
    core::ThrowIfFailed(
        m_device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, cmdAlloc.Get(), nullptr, IID_PPV_ARGS(&cmdList)),
        "ReadbackTexture3D::CreateCmdList");

    Dx12CommandContext copyCtx;
    copyCtx.BindExternalCommandList(cmdList.Get(), nullptr);

    const ResourceState prevState = dxTex.GetState();
    copyCtx.Transition(dxTex, ResourceState::CopySource);

    D3D12_TEXTURE_COPY_LOCATION dstLoc = {};
    dstLoc.pResource = readbackBuffer.Get();
    dstLoc.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    dstLoc.PlacedFootprint = footprint;

    D3D12_TEXTURE_COPY_LOCATION srcLoc = {};
    srcLoc.pResource = dxTex.GetResource();
    srcLoc.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    srcLoc.SubresourceIndex = 0;

    cmdList->CopyTextureRegion(&dstLoc, 0, 0, 0, &srcLoc, nullptr);
    copyCtx.Transition(dxTex, prevState);

    core::ThrowIfFailed(cmdList->Close(), "ReadbackTexture3D::Close");
    ID3D12CommandList* execLists[] = {cmdList.Get()};
    m_queue.GetQueue()->ExecuteCommandLists(1, execLists);
    m_queue.WaitIdle();

    outContiguousData.assign(static_cast<size_t>(resX) * resY * resZ * bpp, 0);

    D3D12_RANGE readRange = {0, static_cast<SIZE_T>(totalReadbackBytes)};
    void* mapped = nullptr;
    if (FAILED(readbackBuffer->Map(0, &readRange, &mapped)) || mapped == nullptr) {
        return false;
    }

    const auto* srcBase = static_cast<const uint8_t*>(mapped) + footprint.Offset;
    const size_t srcRowPitch = footprint.Footprint.RowPitch;
    const size_t srcSlicePitch = srcRowPitch * numRows;
    const size_t dstRowBytes = static_cast<size_t>(resX) * bpp;
    const size_t dstSliceBytes = dstRowBytes * resY;

    for (uint32_t z = 0; z < resZ; ++z) {
        for (uint32_t y = 0; y < resY; ++y) {
            const uint8_t* srcRow = srcBase + z * srcSlicePitch + y * srcRowPitch;
            uint8_t* dstRow = outContiguousData.data() + z * dstSliceBytes + y * dstRowBytes;
            std::memcpy(dstRow, srcRow, dstRowBytes);
        }
    }

    D3D12_RANGE emptyWrite = {0, 0};
    readbackBuffer->Unmap(0, &emptyWrite);
    return true;
}

std::unique_ptr<IDevice> CreateDx12Device() {
    return std::make_unique<Dx12Device>();
}

} // namespace caelum::rhi::dx12
