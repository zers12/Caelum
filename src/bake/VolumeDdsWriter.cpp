#include "bake/VolumeDdsWriter.h"
#include <fstream>

namespace caelum::bake {

namespace {

constexpr uint32_t kDdsMagic = 0x20534444u; // "DDS "
constexpr uint32_t kDdsFourCcDx10 = 0x30315844u; // "DX10"
constexpr uint32_t kDdsFormatRgba8Unorm = 28u;   // Standard DDS DX10 enum value for RGBA8_UNORM
constexpr uint32_t kDdsDimensionTexture3D = 4u;  // Standard DDS DX10 dimension value for 3D texture

#pragma pack(push, 1)
struct DdsPixelFormat {
    uint32_t size = 32;
    uint32_t flags = 0x4; // DDPF_FOURCC
    uint32_t fourCC = kDdsFourCcDx10;
    uint32_t rgbBitCount = 0;
    uint32_t rBitMask = 0;
    uint32_t gBitMask = 0;
    uint32_t bBitMask = 0;
    uint32_t aBitMask = 0;
};

struct DdsHeader {
    uint32_t size = 124;
    uint32_t flags = 0x1 | 0x2 | 0x4 | 0x8 | 0x1000 | 0x800000; // CAPS|HEIGHT|WIDTH|PITCH|PIXELFORMAT|DEPTH
    uint32_t height = 0;
    uint32_t width = 0;
    uint32_t pitchOrLinearSize = 0;
    uint32_t depth = 0;
    uint32_t mipMapCount = 1;
    uint32_t reserved1[11] = {};
    DdsPixelFormat ddspf{};
    uint32_t caps = 0x1000;    // DDSCAPS_TEXTURE
    uint32_t caps2 = 0x200000; // DDSCAPS2_VOLUME
    uint32_t caps3 = 0;
    uint32_t caps4 = 0;
    uint32_t reserved2 = 0;
};

struct DdsHeaderDx10 {
    uint32_t formatCode = kDdsFormatRgba8Unorm;
    uint32_t resourceDimension = kDdsDimensionTexture3D;
    uint32_t miscFlag = 0;
    uint32_t arraySize = 1;
    uint32_t miscFlags2 = 0;
};
#pragma pack(pop)

} // namespace

bool VolumeDdsWriter::WriteVolumeRgba8(
    const std::filesystem::path& filePath,
    uint32_t width,
    uint32_t height,
    uint32_t depth,
    const std::vector<uint8_t>& voxels) {
    std::ofstream ofs(filePath, std::ios::binary | std::ios::trunc);
    if (!ofs) {
        return false;
    }

    DdsHeader hdr{};
    hdr.width = width;
    hdr.height = height;
    hdr.depth = depth;
    hdr.pitchOrLinearSize = width * 4u;
    DdsHeaderDx10 dx10{};

    ofs.write(reinterpret_cast<const char*>(&kDdsMagic), sizeof(kDdsMagic));
    ofs.write(reinterpret_cast<const char*>(&hdr), sizeof(hdr));
    ofs.write(reinterpret_cast<const char*>(&dx10), sizeof(dx10));
    ofs.write(reinterpret_cast<const char*>(voxels.data()), static_cast<std::streamsize>(voxels.size()));
    return ofs.good();
}

} // namespace caelum::bake
