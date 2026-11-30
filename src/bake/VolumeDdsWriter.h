#pragma once

#include <cstdint>
#include <filesystem>
#include <vector>

namespace caelum::bake {

class VolumeDdsWriter {
public:
    static bool WriteVolumeRgba8(
        const std::filesystem::path& filePath,
        uint32_t width,
        uint32_t height,
        uint32_t depth,
        const std::vector<uint8_t>& voxels);
};

} // namespace caelum::bake
