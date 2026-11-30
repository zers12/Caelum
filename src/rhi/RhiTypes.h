#pragma once

#include <cstdint>
#include <string>

namespace caelum::rhi {

constexpr uint32_t kMaxComputeSrvSlots = 6;
constexpr uint32_t kMaxComputeUavSlots = 2;
constexpr uint32_t kDefaultFramesInFlight = 3;

enum class BackendType : uint8_t {
    D3D12 = 0,
    Vulkan = 1
};

enum class TextureDimension : uint8_t {
    Texture2D = 0,
    Texture3D = 1
};

enum class TextureFormat : uint8_t {
    Unknown = 0,
    R32Float,
    R8G8B8A8Unorm,
    R11G11B10Float,
    R16G16B16A16Float
};

enum class ResourceState : uint8_t {
    Undefined = 0,
    Common,
    ShaderRead,      // Non-pixel / compute shader read
    PixelShaderRead, // Pixel shader read (e.g., ImGui sampling)
    AllShaderRead,   // Both compute & pixel shader read
    UnorderedAccess,
    CopySource,
    CopyDest,
    RenderTarget,
    Present
};

struct TextureDesc {
    uint32_t width = 1;
    uint32_t height = 1;
    uint32_t depth = 1;
    uint32_t mipLevels = 1;
    TextureDimension dimension = TextureDimension::Texture2D;
    TextureFormat format = TextureFormat::R8G8B8A8Unorm;
    bool allowUnorderedAccess = false;
    bool createChannelSwizzleViews = false;
    ResourceState initialState = ResourceState::ShaderRead;
};

struct SwapChainDesc {
    void* nativeWindowHandle = nullptr;
    uint32_t width = 1;
    uint32_t height = 1;
    uint32_t bufferCount = kDefaultFramesInFlight;
    TextureFormat format = TextureFormat::R8G8B8A8Unorm;
};

struct GpuPassTiming {
    std::string name;
    float milliseconds = 0.0f;
};

} // namespace caelum::rhi
