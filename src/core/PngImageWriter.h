#pragma once

#include <cstdint>
#include <filesystem>
#include <vector>

namespace caelum::core {

class PngImageWriter {
public:
    static bool SaveRgba8(
        const std::filesystem::path& pngPath,
        uint32_t width,
        uint32_t height,
        const std::vector<uint8_t>& rgba8Pixels);
};

} // namespace caelum::core
