#pragma once

#include <Windows.h>
#include <cstdio>
#include <stdexcept>
#include <string>

namespace caelum::core {

inline void ThrowIfFailed(HRESULT hr, const char* context) {
    if (FAILED(hr)) {
        char buf[256] = {};
        std::snprintf(buf, sizeof(buf), "%s failed (HRESULT=0x%08X)", context, static_cast<unsigned int>(hr));
        throw std::runtime_error(buf);
    }
}

} // namespace caelum::core
