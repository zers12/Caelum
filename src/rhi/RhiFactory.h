#pragma once

#include "rhi/IDevice.h"
#include "rhi/RhiTypes.h"
#include <memory>

namespace caelum::rhi {

std::unique_ptr<IDevice> CreateDevice(BackendType backend = BackendType::D3D12);

} // namespace caelum::rhi
