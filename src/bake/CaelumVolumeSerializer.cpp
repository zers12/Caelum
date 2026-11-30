#include "bake/CaelumVolumeSerializer.h"
#include <fstream>

namespace caelum::bake {

bool CaelumVolumeSerializer::WriteFile(
    const std::filesystem::path& filePath,
    const CaelumVolumeHeader& header,
    const std::vector<uint8_t>& voxels) {
    std::ofstream ofs(filePath, std::ios::binary | std::ios::trunc);
    if (!ofs) {
        return false;
    }
    ofs.write(reinterpret_cast<const char*>(&header), sizeof(header));
    ofs.write(reinterpret_cast<const char*>(voxels.data()), static_cast<std::streamsize>(voxels.size()));
    return ofs.good();
}

} // namespace caelum::bake
