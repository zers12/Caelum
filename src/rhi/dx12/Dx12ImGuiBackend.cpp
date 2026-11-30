#include "rhi/dx12/Dx12ImGuiBackend.h"
#include "rhi/dx12/Dx12CommandContext.h"
#include "rhi/dx12/Dx12FormatUtils.h"
#include <imgui.h>
#include <imgui_impl_dx12.h>

namespace caelum::rhi::dx12 {

void Dx12ImGuiBackend::AllocateSrvDescriptor(
    ImGui_ImplDX12_InitInfo* info,
    D3D12_CPU_DESCRIPTOR_HANDLE* outCpuHandle,
    D3D12_GPU_DESCRIPTOR_HANDLE* outGpuHandle) {
    auto* state = static_cast<SrvAllocatorState*>(info->UserData);
    const Dx12DescriptorHandle handle = state->heap->Allocate();
    state->cpuPtrToIndex[handle.cpu.ptr] = handle.index;
    *outCpuHandle = handle.cpu;
    *outGpuHandle = handle.gpu;
}

void Dx12ImGuiBackend::FreeSrvDescriptor(
    ImGui_ImplDX12_InitInfo* info,
    D3D12_CPU_DESCRIPTOR_HANDLE cpuHandle,
    D3D12_GPU_DESCRIPTOR_HANDLE) {
    auto* state = static_cast<SrvAllocatorState*>(info->UserData);
    auto it = state->cpuPtrToIndex.find(cpuHandle.ptr);
    if (it != state->cpuPtrToIndex.end()) {
        state->heap->Free(it->second);
        state->cpuPtrToIndex.erase(it);
    }
}

Dx12ImGuiBackend::Dx12ImGuiBackend(
    ID3D12Device* device,
    ID3D12CommandQueue* queue,
    Dx12DescriptorHeap& srvHeap,
    uint32_t numFramesInFlight,
    TextureFormat rtvFormat) {
    m_srvAllocator.heap = &srvHeap;
    m_srvAllocator.cpuPtrToIndex.clear();

    ImGui_ImplDX12_InitInfo initInfo = {};
    initInfo.Device = device;
    initInfo.CommandQueue = queue;
    initInfo.NumFramesInFlight = static_cast<int>(numFramesInFlight);
    initInfo.RTVFormat = ToDxgiFormat(rtvFormat);
    initInfo.DSVFormat = DXGI_FORMAT_UNKNOWN;
    initInfo.SrvDescriptorHeap = srvHeap.GetHeap();
    initInfo.UserData = &m_srvAllocator;
    initInfo.SrvDescriptorAllocFn = AllocateSrvDescriptor;
    initInfo.SrvDescriptorFreeFn = FreeSrvDescriptor;

    ImGui_ImplDX12_Init(&initInfo);
    m_initialized = true;
}

Dx12ImGuiBackend::~Dx12ImGuiBackend() {
    Shutdown();
}

void Dx12ImGuiBackend::BeginFrame() {
    if (m_initialized) {
        ImGui_ImplDX12_NewFrame();
    }
}

void Dx12ImGuiBackend::Render(ICommandContext& cmd) {
    if (!m_initialized) {
        return;
    }
    auto& dxCmd = static_cast<Dx12CommandContext&>(cmd);
    ImGui_ImplDX12_RenderDrawData(ImGui::GetDrawData(), dxCmd.GetNativeCommandList());
}

void Dx12ImGuiBackend::Shutdown() {
    if (!m_initialized) {
        return;
    }
    ImGui_ImplDX12_Shutdown();
    m_srvAllocator.cpuPtrToIndex.clear();
    m_srvAllocator.heap = nullptr;
    m_initialized = false;
}

} // namespace caelum::rhi::dx12
