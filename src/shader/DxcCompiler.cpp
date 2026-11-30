#include "shader/DxcCompiler.h"
#include "core/Win32Result.h"
#include <cstring>

namespace caelum::shader {

namespace {

std::wstring Utf8ToWide(const std::string& utf8) {
    if (utf8.empty()) {
        return {};
    }
    const int size = MultiByteToWideChar(
        CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    if (size <= 0) {
        return {};
    }
    std::wstring out(static_cast<size_t>(size), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), out.data(), size);
    return out;
}

const wchar_t* StageToTargetProfile(ShaderStage stage) {
    switch (stage) {
    case ShaderStage::Compute:
        return L"cs_6_0";
    }
    return L"cs_6_0";
}

} // namespace

void DxcCompiler::Initialize() {
    core::ThrowIfFailed(DxcCreateInstance(CLSID_DxcUtils, IID_PPV_ARGS(&m_utils)), "DxcCreateInstance(Utils)");
    core::ThrowIfFailed(DxcCreateInstance(CLSID_DxcCompiler, IID_PPV_ARGS(&m_compiler)), "DxcCreateInstance(Compiler)");
    core::ThrowIfFailed(m_utils->CreateDefaultIncludeHandler(&m_includeHandler), "CreateDefaultIncludeHandler");
}

ShaderCompileResult DxcCompiler::CompileFromFile(const ShaderCompileRequest& request) const {
    ShaderCompileResult output;

    const std::wstring widePath = request.filePath.wstring();
    const std::wstring wideEntry = Utf8ToWide(request.entryPoint);
    const wchar_t* targetProfile = StageToTargetProfile(request.stage);

    Microsoft::WRL::ComPtr<IDxcBlobEncoding> sourceBlob;
    const HRESULT loadHr = m_utils->LoadFile(widePath.c_str(), nullptr, &sourceBlob);
    if (FAILED(loadHr)) {
        output.errorMessage = "Failed to load HLSL file: " + request.filePath.string();
        return output;
    }

    DxcBuffer sourceBuffer = {};
    sourceBuffer.Ptr = sourceBlob->GetBufferPointer();
    sourceBuffer.Size = sourceBlob->GetBufferSize();
    sourceBuffer.Encoding = DXC_CP_UTF8;

    const std::wstring includeDir = request.filePath.parent_path().wstring();

    std::vector<LPCWSTR> args;
    args.push_back(widePath.c_str());
    args.push_back(L"-E");
    args.push_back(wideEntry.c_str());
    args.push_back(L"-T");
    args.push_back(targetProfile);
    if (!includeDir.empty()) {
        args.push_back(L"-I");
        args.push_back(includeDir.c_str());
    }
    if (request.targetFormat == ShaderTargetFormat::Spirv) {
        args.push_back(L"-spirv");
        args.push_back(L"-fvk-use-dx-layout");
    }
    if (request.debugInfo) {
        args.push_back(L"-Zi");
        args.push_back(L"-Qembed_debug");
        args.push_back(L"-Od");
    } else {
        args.push_back(L"-O3");
    }

    Microsoft::WRL::ComPtr<IDxcResult> result;
    const HRESULT compileHr = m_compiler->Compile(
        &sourceBuffer,
        args.data(),
        static_cast<UINT32>(args.size()),
        m_includeHandler.Get(),
        IID_PPV_ARGS(&result));
    if (FAILED(compileHr) || !result) {
        output.errorMessage = "IDxcCompiler3::Compile failed.";
        return output;
    }

    Microsoft::WRL::ComPtr<IDxcBlobUtf8> errors;
    if (SUCCEEDED(result->GetOutput(DXC_OUT_ERRORS, IID_PPV_ARGS(&errors), nullptr)) &&
        errors && errors->GetStringLength() > 0) {
        output.errorMessage.assign(errors->GetStringPointer(), errors->GetStringLength());
    }

    HRESULT status = E_FAIL;
    if (FAILED(result->GetStatus(&status)) || FAILED(status)) {
        return output;
    }

    Microsoft::WRL::ComPtr<IDxcBlob> objectBlob;
    if (FAILED(result->GetOutput(DXC_OUT_OBJECT, IID_PPV_ARGS(&objectBlob), nullptr)) || !objectBlob) {
        output.errorMessage = "Failed to retrieve compiled shader bytecode blob.";
        return output;
    }

    output.bytecode.resize(objectBlob->GetBufferSize());
    std::memcpy(output.bytecode.data(), objectBlob->GetBufferPointer(), output.bytecode.size());
    output.success = true;
    return output;
}

std::unique_ptr<IShaderCompiler> CreateDxcCompiler() {
    auto compiler = std::make_unique<DxcCompiler>();
    compiler->Initialize();
    return compiler;
}

std::filesystem::path ResolveShaderDirectory() {
    wchar_t exePath[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exePath, MAX_PATH);
    std::filesystem::path dir = std::filesystem::path(exePath).parent_path();

    for (int depth = 0; depth < 6; ++depth) {
        const std::filesystem::path candidate = dir / "shaders";
        if (std::filesystem::exists(candidate) && std::filesystem::is_directory(candidate)) {
            return candidate;
        }
        if (!dir.has_parent_path()) {
            break;
        }
        dir = dir.parent_path();
    }
    return std::filesystem::current_path() / "shaders";
}

} // namespace caelum::shader
