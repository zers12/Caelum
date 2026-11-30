#pragma once

#include "rhi/ITexture.h"
#include <imgui.h>
#include <cstdint>

namespace caelum::ui {

// Graphics-API-agnostic texture wrapper passed into ImGui widgets/panels.
struct UiTextureHandle {
    uint64_t opaqueId = 0;
    uint32_t width = 0;
    uint32_t height = 0;

    bool IsValid() const { return opaqueId != 0 && width > 0 && height > 0; }

    ImTextureID ToImTextureId() const {
        return static_cast<ImTextureID>(opaqueId);
    }

    static UiTextureHandle FromRhiTexture(const rhi::ITexture* texture) {
        if (texture == nullptr) {
            return {};
        }
        return UiTextureHandle{texture->GetUiTextureId(), texture->GetWidth(), texture->GetHeight()};
    }

    static UiTextureHandle FromRhiTextureChannel(const rhi::ITexture* texture, uint32_t channelIndex) {
        if (texture == nullptr) {
            return {};
        }
        return UiTextureHandle{texture->GetUiChannelTextureId(channelIndex), texture->GetWidth(), texture->GetHeight()};
    }
};

} // namespace caelum::ui
