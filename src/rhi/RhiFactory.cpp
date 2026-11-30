#include "rhi/RhiFactory.h"
#include <stdexcept>

namespace caelum::rhi {

namespace dx12 {
std::unique_ptr<IDevice> CreateDx12Device();
} // namespace dx12

std::unique_ptr<IDevice> CreateDevice(BackendType backend) {
    switch (backend) {
    case BackendType::D3D12:
        return dx12::CreateDx12Device();
    case BackendType::Vulkan:
        throw std::runtime_error("Vulkan RHI backend is not implemented yet.");
    }
    throw std::runtime_error("Unsupported RHI backend requested.");
}

} // namespace caelum::rhi
