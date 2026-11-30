#pragma once

#include "rhi/IImGuiBackend.h"
#include "rhi/RhiTypes.h"
#include "rhi/dx12/Dx12DescriptorHeap.h"
#include <d3d12.h>
#include <cstdint>
#include <unordered_map>

struct ImGui_ImplDX12_InitInfo;

namespace caelum::rhi::dx12 {

class Dx12ImGuiBackend final : public IImGuiBackend {
public:
    Dx12ImGuiBackend(
        ID3D12Device* device,
        ID3D12CommandQueue* queue,
        Dx12DescriptorHeap& srvHeap,
        uint32_t numFramesInFlight,
        TextureFormat rtvFormat);
    ~Dx12ImGuiBackend() override;

    Dx12ImGuiBackend(const Dx12ImGuiBackend&) = delete;
    Dx12ImGuiBackend& operator=(const Dx12ImGuiBackend&) = delete;

    void BeginFrame() override;
    void Render(ICommandContext& cmd) override;
    void Shutdown() override;

private:
    struct SrvAllocatorState {
        Dx12DescriptorHeap* heap = nullptr;
        std::unordered_map<UINT64, uint32_t> cpuPtrToIndex;
    };

    static void AllocateSrvDescriptor(
        ImGui_ImplDX12_InitInfo* info,
        D3D12_CPU_DESCRIPTOR_HANDLE* outCpuHandle,
        D3D12_GPU_DESCRIPTOR_HANDLE* outGpuHandle);

    static void FreeSrvDescriptor(
        ImGui_ImplDX12_InitInfo* info,
        D3D12_CPU_DESCRIPTOR_HANDLE cpuHandle,
        D3D12_GPU_DESCRIPTOR_HANDLE gpuHandle);

    SrvAllocatorState m_srvAllocator;
    bool m_initialized = false;
};

} // namespace caelum::rhi::dx12
