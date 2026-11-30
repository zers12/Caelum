#pragma once

#include "model/CloudAuthoringParams.h"
#include "rhi/ICommandContext.h"
#include "rhi/IDevice.h"
#include "rhi/ITexture.h"
#include "rhi/ITextureUploadBuffer.h"
#include <cstdint>
#include <memory>

namespace caelum::render {

class VerticalProfileLutPass {
public:
    static constexpr uint32_t kLutResolution = 256;

    void Initialize(rhi::IDevice& device);
    void Shutdown();

    void UpdateLut(
        rhi::ICommandContext& cmd,
        uint32_t frameIndex,
        const model::VerticalProfileParams& profile);

    rhi::ITexture& GetLutTexture() { return *m_lutTexture; }

private:
    std::unique_ptr<rhi::ITexture> m_lutTexture;
    std::unique_ptr<rhi::ITextureUploadBuffer> m_uploadBuffer;
};

} // namespace caelum::render
