#include "rhi/dx12/Dx12GpuProfiler.h"
#include "core/Win32Result.h"
#include "rhi/dx12/Dx12CommandContext.h"

namespace caelum::rhi::dx12 {

Dx12GpuProfiler::Dx12GpuProfiler(ID3D12Device* device, ID3D12CommandQueue* queue) {
    if (FAILED(queue->GetTimestampFrequency(&m_timestampFrequency)) || m_timestampFrequency == 0) {
        m_supported = false;
        return;
    }

    const uint32_t totalQueries = kMaxPasses * 2 * kFramesInFlight;
    D3D12_QUERY_HEAP_DESC heapDesc = {};
    heapDesc.Type = D3D12_QUERY_HEAP_TYPE_TIMESTAMP;
    heapDesc.Count = totalQueries;

    if (FAILED(device->CreateQueryHeap(&heapDesc, IID_PPV_ARGS(&m_queryHeap)))) {
        m_supported = false;
        return;
    }

    D3D12_HEAP_PROPERTIES rbHeap = {};
    rbHeap.Type = D3D12_HEAP_TYPE_READBACK;

    D3D12_RESOURCE_DESC rbDesc = {};
    rbDesc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    rbDesc.Width = static_cast<UINT64>(totalQueries) * sizeof(uint64_t);
    rbDesc.Height = 1;
    rbDesc.DepthOrArraySize = 1;
    rbDesc.MipLevels = 1;
    rbDesc.SampleDesc.Count = 1;
    rbDesc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;

    core::ThrowIfFailed(
        device->CreateCommittedResource(
            &rbHeap,
            D3D12_HEAP_FLAG_NONE,
            &rbDesc,
            D3D12_RESOURCE_STATE_COPY_DEST,
            nullptr,
            IID_PPV_ARGS(&m_readbackBuffer)),
        "Dx12GpuProfiler::CreateReadbackBuffer");

    m_recordedPassCounts.fill(0);
    m_supported = true;
}

void Dx12GpuProfiler::BeginFrame(uint32_t frameIndex) {
    m_currentFrame = frameIndex % kFramesInFlight;
    m_activePassCount = 0;

    if (!m_supported) {
        return;
    }

    const uint32_t completedCount = m_recordedPassCounts[m_currentFrame];
    if (completedCount == 0) {
        return;
    }

    const uint32_t baseQuery = m_currentFrame * kMaxPasses * 2;
    D3D12_RANGE readRange = {
        static_cast<SIZE_T>(baseQuery * sizeof(uint64_t)),
        static_cast<SIZE_T>((baseQuery + completedCount * 2) * sizeof(uint64_t))
    };

    void* mapped = nullptr;
    if (SUCCEEDED(m_readbackBuffer->Map(0, &readRange, &mapped)) && mapped != nullptr) {
        const auto* timestamps = static_cast<const uint64_t*>(mapped) + baseQuery;
        m_latestTimings.clear();
        m_latestTimings.reserve(completedCount);
        float sumMs = 0.0f;

        const double invFreqMs = 1000.0 / static_cast<double>(m_timestampFrequency);
        for (uint32_t i = 0; i < completedCount; ++i) {
            const uint64_t t0 = timestamps[i * 2 + 0];
            const uint64_t t1 = timestamps[i * 2 + 1];
            const float ms = (t1 >= t0) ? static_cast<float>(static_cast<double>(t1 - t0) * invFreqMs) : 0.0f;
            GpuPassTiming item;
            item.name = m_passNames[m_currentFrame][i];
            item.milliseconds = ms;
            m_latestTimings.push_back(std::move(item));
            sumMs += ms;
        }
        m_totalGpuMs = sumMs;

        D3D12_RANGE emptyWrite = {0, 0};
        m_readbackBuffer->Unmap(0, &emptyWrite);
    }
}

uint32_t Dx12GpuProfiler::BeginPass(ICommandContext& cmd, const char* passName) {
    if (!m_supported || m_activePassCount >= kMaxPasses) {
        return UINT32_MAX;
    }
    auto& dxCmd = static_cast<Dx12CommandContext&>(cmd);
    const uint32_t passIdx = m_activePassCount++;
    m_passNames[m_currentFrame][passIdx] = passName;
    const uint32_t queryIndex = m_currentFrame * kMaxPasses * 2 + passIdx * 2;
    dxCmd.GetNativeCommandList()->EndQuery(m_queryHeap.Get(), D3D12_QUERY_TYPE_TIMESTAMP, queryIndex);
    return passIdx;
}

void Dx12GpuProfiler::EndPass(ICommandContext& cmd, uint32_t passHandle) {
    if (!m_supported || passHandle >= kMaxPasses) {
        return;
    }
    auto& dxCmd = static_cast<Dx12CommandContext&>(cmd);
    const uint32_t queryIndex = m_currentFrame * kMaxPasses * 2 + passHandle * 2 + 1;
    dxCmd.GetNativeCommandList()->EndQuery(m_queryHeap.Get(), D3D12_QUERY_TYPE_TIMESTAMP, queryIndex);
}

void Dx12GpuProfiler::EndFrame(ICommandContext& cmd) {
    if (!m_supported || m_activePassCount == 0) {
        m_recordedPassCounts[m_currentFrame] = 0;
        return;
    }
    auto& dxCmd = static_cast<Dx12CommandContext&>(cmd);
    m_recordedPassCounts[m_currentFrame] = m_activePassCount;
    const uint32_t baseQuery = m_currentFrame * kMaxPasses * 2;
    const uint32_t numQueries = m_activePassCount * 2;
    dxCmd.GetNativeCommandList()->ResolveQueryData(
        m_queryHeap.Get(),
        D3D12_QUERY_TYPE_TIMESTAMP,
        baseQuery,
        numQueries,
        m_readbackBuffer.Get(),
        static_cast<UINT64>(baseQuery) * sizeof(uint64_t));
}

} // namespace caelum::rhi::dx12
