#pragma once

#include "rhi/RhiTypes.h"
#include <cstdint>
#include <vector>

namespace caelum::rhi {

class ICommandContext;

class IGpuProfiler {
public:
    virtual ~IGpuProfiler() = default;

    virtual void BeginFrame(uint32_t frameIndex) = 0;
    virtual uint32_t BeginPass(ICommandContext& cmd, const char* passName) = 0;
    virtual void EndPass(ICommandContext& cmd, uint32_t passHandle) = 0;
    virtual void EndFrame(ICommandContext& cmd) = 0;

    virtual const std::vector<GpuPassTiming>& GetTimings() const = 0;
    virtual float GetTotalGpuMs() const = 0;
};

class ScopedGpuPass {
public:
    ScopedGpuPass(IGpuProfiler& profiler, ICommandContext& cmd, const char* passName)
        : m_profiler(profiler), m_cmd(cmd), m_handle(profiler.BeginPass(cmd, passName)) {}

    ~ScopedGpuPass() {
        m_profiler.EndPass(m_cmd, m_handle);
    }

    ScopedGpuPass(const ScopedGpuPass&) = delete;
    ScopedGpuPass& operator=(const ScopedGpuPass&) = delete;

private:
    IGpuProfiler& m_profiler;
    ICommandContext& m_cmd;
    uint32_t m_handle = UINT32_MAX;
};

} // namespace caelum::rhi
