#pragma once

#include "rhi/IGpuProfiler.h"
#include <d3d12.h>
#include <wrl/client.h>
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace caelum::rhi::dx12 {

class Dx12GpuProfiler final : public IGpuProfiler {
public:
    static constexpr uint32_t kMaxPasses = 16;
    static constexpr uint32_t kFramesInFlight = kDefaultFramesInFlight;

    Dx12GpuProfiler(ID3D12Device* device, ID3D12CommandQueue* queue);
    ~Dx12GpuProfiler() override = default;

    Dx12GpuProfiler(const Dx12GpuProfiler&) = delete;
    Dx12GpuProfiler& operator=(const Dx12GpuProfiler&) = delete;

    void BeginFrame(uint32_t frameIndex) override;
    uint32_t BeginPass(ICommandContext& cmd, const char* passName) override;
    void EndPass(ICommandContext& cmd, uint32_t passHandle) override;
    void EndFrame(ICommandContext& cmd) override;

    const std::vector<GpuPassTiming>& GetTimings() const override { return m_latestTimings; }
    float GetTotalGpuMs() const override { return m_totalGpuMs; }

private:
    Microsoft::WRL::ComPtr<ID3D12QueryHeap> m_queryHeap;
    Microsoft::WRL::ComPtr<ID3D12Resource> m_readbackBuffer;

    uint64_t m_timestampFrequency = 0;
    uint32_t m_currentFrame = 0;
    uint32_t m_activePassCount = 0;
    std::array<uint32_t, kFramesInFlight> m_recordedPassCounts{};
    std::array<std::array<std::string, kMaxPasses>, kFramesInFlight> m_passNames;

    std::vector<GpuPassTiming> m_latestTimings;
    float m_totalGpuMs = 0.0f;
    bool m_supported = false;
};

} // namespace caelum::rhi::dx12
