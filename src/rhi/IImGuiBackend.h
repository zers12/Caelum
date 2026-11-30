#pragma once

namespace caelum::rhi {

class ICommandContext;

class IImGuiBackend {
public:
    virtual ~IImGuiBackend() = default;

    virtual void BeginFrame() = 0;
    virtual void Render(ICommandContext& cmd) = 0;
    virtual void Shutdown() = 0;
};

} // namespace caelum::rhi
