#include "rhi/dx12/Dx12SwapChain.h"
#include "core/Win32Result.h"
#include "rhi/dx12/Dx12FormatUtils.h"
#include <algorithm>
#include <cstring>

namespace caelum::rhi::dx12 {

Dx12SwapChain::Dx12SwapChain(
    ID3D12Device* device,
    IDXGIFactory6* factory,
    Dx12CommandQueue& queue,
    Dx12DescriptorHeap& rtvHeap,
    const SwapChainDesc& desc)
    : m_device(device),
      m_queue(&queue),
      m_rtvHeap(&rtvHeap),
      m_bufferCount(std::max(desc.bufferCount, 2u)),
      m_width(std::max(desc.width, 1u)),
      m_height(std::max(desc.height, 1u)),
      m_format(desc.format) {
    HWND hwnd = static_cast<HWND>(desc.nativeWindowHandle);

    DXGI_SWAP_CHAIN_DESC1 scDesc = {};
    scDesc.BufferCount = m_bufferCount;
    scDesc.Width = m_width;
    scDesc.Height = m_height;
    scDesc.Format = ToDxgiFormat(m_format);
    scDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    scDesc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    scDesc.SampleDesc.Count = 1;

    Microsoft::WRL::ComPtr<IDXGISwapChain1> swapChain1;
    core::ThrowIfFailed(
        factory->CreateSwapChainForHwnd(queue.GetQueue(), hwnd, &scDesc, nullptr, nullptr, &swapChain1),
        "CreateSwapChainForHwnd");
    core::ThrowIfFailed(factory->MakeWindowAssociation(hwnd, DXGI_MWA_NO_ALT_ENTER), "MakeWindowAssociation");
    core::ThrowIfFailed(swapChain1.As(&m_swapChain), "IDXGISwapChain3");

    m_backBuffers.resize(m_bufferCount);
    m_rtvHandles.resize(m_bufferCount);
    m_fenceValues.assign(m_bufferCount, 0);
    for (uint32_t i = 0; i < m_bufferCount; ++i) {
        m_rtvHandles[i] = m_rtvHeap->Allocate();
    }
    CreateRenderTargetViews();
}

Dx12SwapChain::~Dx12SwapChain() {
    if (m_queue != nullptr) {
        m_queue->WaitIdle();
    }
    ReleaseBackBuffers();
    if (m_rtvHeap != nullptr) {
        for (auto& h : m_rtvHandles) {
            if (h.IsValid()) {
                m_rtvHeap->Free(h.index);
                h = {};
            }
        }
    }
    m_swapChain.Reset();
}

void Dx12SwapChain::Resize(uint32_t width, uint32_t height) {
    const uint32_t newWidth = std::max(width, 1u);
    const uint32_t newHeight = std::max(height, 1u);
    if (newWidth == m_width && newHeight == m_height) {
        return;
    }

    m_queue->WaitIdle();
    m_lastPresentedIndex = UINT32_MAX;
    ReleaseBackBuffers();

    core::ThrowIfFailed(
        m_swapChain->ResizeBuffers(m_bufferCount, newWidth, newHeight, ToDxgiFormat(m_format), 0),
        "ResizeBuffers");

    m_width = newWidth;
    m_height = newHeight;
    std::fill(m_fenceValues.begin(), m_fenceValues.end(), 0);
    CreateRenderTargetViews();
}

void Dx12SwapChain::Present(bool vsync) {
    m_lastPresentedIndex = GetCurrentBackBufferIndex();
    core::ThrowIfFailed(m_swapChain->Present(vsync ? 1 : 0, 0), "SwapChain::Present");
}

uint32_t Dx12SwapChain::GetCurrentBackBufferIndex() const {
    return m_swapChain->GetCurrentBackBufferIndex();
}

ID3D12Resource* Dx12SwapChain::GetCurrentBackBuffer() const {
    return m_backBuffers[GetCurrentBackBufferIndex()].Get();
}

D3D12_CPU_DESCRIPTOR_HANDLE Dx12SwapChain::GetCurrentRtv() const {
    return m_rtvHandles[GetCurrentBackBufferIndex()].cpu;
}

bool Dx12SwapChain::CaptureLastPresentedRgba8(
    std::vector<uint8_t>& outRgba8,
    uint32_t& outWidth,
    uint32_t& outHeight) {
    if (m_lastPresentedIndex >= m_backBuffers.size() || !m_backBuffers[m_lastPresentedIndex] ||
        m_width == 0 || m_height == 0) {
        return false;
    }

    m_queue->WaitIdle();

    ID3D12Resource* texture = m_backBuffers[m_lastPresentedIndex].Get();
    const D3D12_RESOURCE_DESC texDesc = texture->GetDesc();
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint = {};
    UINT numRows = 0;
    UINT64 rowSizeInBytes = 0;
    UINT64 totalBytes = 0;
    m_device->GetCopyableFootprints(&texDesc, 0, 1, 0, &footprint, &numRows, &rowSizeInBytes, &totalBytes);

    D3D12_HEAP_PROPERTIES rbHeap = {};
    rbHeap.Type = D3D12_HEAP_TYPE_READBACK;
    D3D12_RESOURCE_DESC rbDesc = {};
    rbDesc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    rbDesc.Width = totalBytes;
    rbDesc.Height = 1;
    rbDesc.DepthOrArraySize = 1;
    rbDesc.MipLevels = 1;
    rbDesc.SampleDesc.Count = 1;
    rbDesc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;

    Microsoft::WRL::ComPtr<ID3D12Resource> readback;
    if (FAILED(m_device->CreateCommittedResource(
            &rbHeap, D3D12_HEAP_FLAG_NONE, &rbDesc, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&readback)))) {
        return false;
    }

    Microsoft::WRL::ComPtr<ID3D12CommandAllocator> alloc;
    Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList> cmd;
    core::ThrowIfFailed(m_device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&alloc)), "Capture::CreateAlloc");
    core::ThrowIfFailed(m_device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, alloc.Get(), nullptr, IID_PPV_ARGS(&cmd)), "Capture::CreateCmd");

    D3D12_RESOURCE_BARRIER toCopy = {};
    toCopy.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    toCopy.Transition.pResource = texture;
    toCopy.Transition.StateBefore = D3D12_RESOURCE_STATE_PRESENT;
    toCopy.Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_SOURCE;
    toCopy.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    cmd->ResourceBarrier(1, &toCopy);

    D3D12_TEXTURE_COPY_LOCATION dstLoc = {};
    dstLoc.pResource = readback.Get();
    dstLoc.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    dstLoc.PlacedFootprint = footprint;

    D3D12_TEXTURE_COPY_LOCATION srcLoc = {};
    srcLoc.pResource = texture;
    srcLoc.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    srcLoc.SubresourceIndex = 0;

    cmd->CopyTextureRegion(&dstLoc, 0, 0, 0, &srcLoc, nullptr);

    D3D12_RESOURCE_BARRIER toPresent = toCopy;
    toPresent.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_SOURCE;
    toPresent.Transition.StateAfter = D3D12_RESOURCE_STATE_PRESENT;
    cmd->ResourceBarrier(1, &toPresent);

    core::ThrowIfFailed(cmd->Close(), "Capture::Close");
    ID3D12CommandList* lists[] = {cmd.Get()};
    m_queue->GetQueue()->ExecuteCommandLists(1, lists);
    m_queue->WaitIdle();

    outWidth = m_width;
    outHeight = m_height;
    outRgba8.resize(static_cast<size_t>(m_width) * m_height * 4u);

    D3D12_RANGE range = {0, static_cast<SIZE_T>(totalBytes)};
    void* mapped = nullptr;
    if (FAILED(readback->Map(0, &range, &mapped)) || mapped == nullptr) {
        return false;
    }

    const auto* srcBase = static_cast<const uint8_t*>(mapped) + footprint.Offset;
    const size_t dstRowBytes = static_cast<size_t>(m_width) * 4u;
    for (uint32_t y = 0; y < m_height; ++y) {
        const uint8_t* srcRow = srcBase + static_cast<size_t>(y) * footprint.Footprint.RowPitch;
        uint8_t* dstRow = outRgba8.data() + static_cast<size_t>(y) * dstRowBytes;
        std::memcpy(dstRow, srcRow, dstRowBytes);
    }

    D3D12_RANGE emptyWrite = {0, 0};
    readback->Unmap(0, &emptyWrite);
    return true;
}

void Dx12SwapChain::CreateRenderTargetViews() {
    for (uint32_t i = 0; i < m_bufferCount; ++i) {
        core::ThrowIfFailed(m_swapChain->GetBuffer(i, IID_PPV_ARGS(&m_backBuffers[i])), "SwapChain::GetBuffer");
        m_device->CreateRenderTargetView(m_backBuffers[i].Get(), nullptr, m_rtvHandles[i].cpu);
    }
}

void Dx12SwapChain::ReleaseBackBuffers() {
    for (auto& buffer : m_backBuffers) {
        buffer.Reset();
    }
}

} // namespace caelum::rhi::dx12
