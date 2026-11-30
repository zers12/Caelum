#pragma once

#include "rhi/ICommandContext.h"
#include "rhi/IDevice.h"
#include "rhi/IImGuiBackend.h"
#include "rhi/ISwapChain.h"
#include <memory>

namespace caelum::ui {

class ImGuiLayer {
public:
    ImGuiLayer() = default;
    ~ImGuiLayer();

    ImGuiLayer(const ImGuiLayer&) = delete;
    ImGuiLayer& operator=(const ImGuiLayer&) = delete;

    void Initialize(void* nativeWindowHandle, rhi::IDevice& device, const rhi::ISwapChain& swapChain);
    void Shutdown();
    void BeginFrame();
    void Render(rhi::ICommandContext& cmd);

private:
    void ApplyAuthoringTheme();

    std::unique_ptr<rhi::IImGuiBackend> m_rhiBackend;
    bool m_initialized = false;
};

} // namespace caelum::ui
