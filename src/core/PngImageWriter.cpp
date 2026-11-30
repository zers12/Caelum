#include "core/PngImageWriter.h"
#include <Windows.h>
#include <objbase.h>
#include <wincodec.h>
#include <wrl/client.h>

namespace caelum::core {

bool PngImageWriter::SaveRgba8(
    const std::filesystem::path& pngPath,
    uint32_t width,
    uint32_t height,
    const std::vector<uint8_t>& rgba8Pixels) {
    const size_t expectedBytes = static_cast<size_t>(width) * height * 4u;
    if (width == 0 || height == 0 || rgba8Pixels.size() < expectedBytes) {
        return false;
    }

    std::vector<uint8_t> bgraPixels(expectedBytes);
    for (size_t i = 0; i < expectedBytes; i += 4u) {
        // Convert RGBA8 -> BGRA8 for universally supported GUID_WICPixelFormat32bppBGRA
        bgraPixels[i + 0] = rgba8Pixels[i + 2];
        bgraPixels[i + 1] = rgba8Pixels[i + 1];
        bgraPixels[i + 2] = rgba8Pixels[i + 0];
        bgraPixels[i + 3] = 255;
    }

    const HRESULT coHr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    const bool needCoUninit = (coHr == S_OK || coHr == S_FALSE);

    std::error_code ec;
    if (pngPath.has_parent_path()) {
        std::filesystem::create_directories(pngPath.parent_path(), ec);
    }

    bool saved = false;
    Microsoft::WRL::ComPtr<IWICImagingFactory> factory;
    if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory)))) {
        Microsoft::WRL::ComPtr<IWICStream> stream;
        if (SUCCEEDED(factory->CreateStream(&stream)) &&
            SUCCEEDED(stream->InitializeFromFilename(pngPath.wstring().c_str(), GENERIC_WRITE))) {
            Microsoft::WRL::ComPtr<IWICBitmapEncoder> encoder;
            if (SUCCEEDED(factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder)) &&
                SUCCEEDED(encoder->Initialize(stream.Get(), WICBitmapEncoderNoCache))) {
                Microsoft::WRL::ComPtr<IWICBitmapFrameEncode> frame;
                if (SUCCEEDED(encoder->CreateNewFrame(&frame, nullptr)) &&
                    SUCCEEDED(frame->Initialize(nullptr)) &&
                    SUCCEEDED(frame->SetSize(width, height))) {
                    WICPixelFormatGUID pf = GUID_WICPixelFormat32bppBGRA;
                    if (SUCCEEDED(frame->SetPixelFormat(&pf)) &&
                        SUCCEEDED(frame->WritePixels(height, width * 4u, static_cast<UINT>(bgraPixels.size()), bgraPixels.data())) &&
                        SUCCEEDED(frame->Commit()) &&
                        SUCCEEDED(encoder->Commit())) {
                        saved = true;
                    }
                }
            }
        }
    }

    if (needCoUninit) {
        CoUninitialize();
    }
    return saved;
}

} // namespace caelum::core
