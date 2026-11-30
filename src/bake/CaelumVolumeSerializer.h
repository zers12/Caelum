#pragma once

#include <cstdint>
#include <filesystem>
#include <vector>

namespace caelum::bake {

enum class CaelumVolumeFormat : uint32_t {
    Rgba8Unorm = 1
};

#pragma pack(push, 1)
struct CaelumVolumeHeader {
    char magic[4] = {'C', 'V', 'O', 'L'};
    uint32_t version = 1;
    uint32_t width = 0;
    uint32_t height = 0;
    uint32_t depth = 0;
    uint32_t format = static_cast<uint32_t>(CaelumVolumeFormat::Rgba8Unorm);
    float boundsMinMeters[3] = {};
    float boundsMaxMeters[3] = {};
    float sliceThicknessMeters = 0.0f;
    uint32_t nonZeroVoxelCount = 0;
};
#pragma pack(pop)

class CaelumVolumeSerializer {
public:
    static bool WriteFile(
        const std::filesystem::path& filePath,
        const CaelumVolumeHeader& header,
        const std::vector<uint8_t>& voxels);
};

} // namespace caelum::bake
