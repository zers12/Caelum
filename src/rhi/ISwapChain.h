#pragma once

#include "rhi/RhiTypes.h"
#include <cstdint>
#include <vector>

namespace caelum::rhi {

class ISwapChain {
public:
    virtual ~ISwapChain() = default;

    virtual void Resize(uint32_t width, uint32_t height) = 0;
    virtual uint32_t GetCurrentBackBufferIndex() const = 0;
    virtual uint32_t GetBufferCount() const = 0;
    virtual uint32_t GetWidth() const = 0;
    virtual uint32_t GetHeight() const = 0;
    virtual TextureFormat GetFormat() const = 0;

    // Synchronously reads back the most recently presented back buffer into tightly packed RGBA8 pixels.
    // Returns false if no frame has been presented since creation or the last resize.
    virtual bool CaptureLastPresentedRgba8(
        std::vector<uint8_t>& outRgba8,
        uint32_t& outWidth,
        uint32_t& outHeight) = 0;
};

} // namespace caelum::rhi
