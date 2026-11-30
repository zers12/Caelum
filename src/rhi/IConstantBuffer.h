#pragma once

#include <cstddef>
#include <cstdint>

namespace caelum::rhi {

class IConstantBuffer {
public:
    virtual ~IConstantBuffer() = default;

    virtual void Update(uint32_t frameSlot, const void* data, size_t sizeBytes) = 0;
    virtual uint32_t GetFrameSlotCount() const = 0;
};

} // namespace caelum::rhi
