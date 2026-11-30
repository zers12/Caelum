#pragma once

#include "rhi/RhiTypes.h"
#include <cstdint>

namespace caelum::rhi {

class ITexture {
public:
    virtual ~ITexture() = default;

    virtual TextureDimension GetDimension() const = 0;
    virtual uint32_t GetWidth() const = 0;
    virtual uint32_t GetHeight() const = 0;
    virtual uint32_t GetDepth() const = 0;
    virtual uint32_t GetMipLevels() const = 0;
    virtual TextureFormat GetFormat() const = 0;
    virtual ResourceState GetState() const = 0;

    // Opaque graphics-API-agnostic identifier suitable for ImGui texture binding.
    virtual uint64_t GetUiTextureId() const = 0;
    virtual uint64_t GetUiChannelTextureId(uint32_t channelIndex) const = 0;
};

} // namespace caelum::rhi
