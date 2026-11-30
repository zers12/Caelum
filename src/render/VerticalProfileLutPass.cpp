#include "render/VerticalProfileLutPass.h"
#include "model/VerticalProfileCurve.h"
#include <array>

namespace caelum::render {

void VerticalProfileLutPass::Initialize(rhi::IDevice& device) {
    rhi::TextureDesc desc;
    desc.width = kLutResolution;
    desc.height = 1;
    desc.dimension = rhi::TextureDimension::Texture2D;
    desc.format = rhi::TextureFormat::R32Float;
    desc.allowUnorderedAccess = false;
    desc.initialState = rhi::ResourceState::ShaderRead;
    m_lutTexture = device.CreateTexture(desc);

    m_uploadBuffer = device.CreateTextureUploadBuffer(
        kLutResolution, 1, rhi::TextureFormat::R32Float, rhi::kDefaultFramesInFlight);
}

void VerticalProfileLutPass::Shutdown() {
    m_uploadBuffer.reset();
    m_lutTexture.reset();
}

void VerticalProfileLutPass::UpdateLut(
    rhi::ICommandContext& cmd,
    uint32_t frameIndex,
    const model::VerticalProfileParams& profile) {
    if (!m_lutTexture || !m_uploadBuffer) {
        return;
    }

    std::array<float, kLutResolution> samples{};
    for (uint32_t i = 0; i < kLutResolution; ++i) {
        const float h = static_cast<float>(i) / static_cast<float>(kLutResolution - 1);
        samples[i] = model::VerticalProfileCurve::EvaluateDensity(profile.controlPoints, h);
    }

    m_uploadBuffer->UpdateData(frameIndex, samples.data(), samples.size() * sizeof(float));

    cmd.Transition(*m_lutTexture, rhi::ResourceState::CopyDest);
    cmd.CopyUploadBufferToTexture2D(*m_uploadBuffer, frameIndex, *m_lutTexture);
    cmd.Transition(*m_lutTexture, rhi::ResourceState::ShaderRead);
}

} // namespace caelum::render
