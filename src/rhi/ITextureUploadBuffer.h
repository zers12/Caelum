#pragma once

#include "rhi/RhiTypes.h"
#include <cstddef>
#include <cstdint>

namespace caelum::rhi {

class ITextureUploadBuffer {
public:
    virtual ~ITextureUploadBuffer() = default;

    virtual void UpdateData(uint32_t frameSlot, const void* data, size_t sizeBytes) = 0;
    virtual uint32_t GetWidth() const = 0;
    virtual uint32_t GetHeight() const = 0;
    virtual TextureFormat GetFormat() const = 0;
};

} // namespace caelum::rhi
