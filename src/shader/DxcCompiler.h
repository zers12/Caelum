#pragma once

#include "shader/IShaderCompiler.h"
#include <Windows.h>
#include <unknwn.h>
#include <objidl.h>
#include <oleauto.h>
#include <dxcapi.h>
#include <wrl/client.h>

namespace caelum::shader {

class DxcCompiler final : public IShaderCompiler {
public:
    DxcCompiler() = default;
    ~DxcCompiler() override = default;

    DxcCompiler(const DxcCompiler&) = delete;
    DxcCompiler& operator=(const DxcCompiler&) = delete;

    void Initialize();

    ShaderCompileResult CompileFromFile(const ShaderCompileRequest& request) const override;

private:
    Microsoft::WRL::ComPtr<IDxcUtils> m_utils;
    Microsoft::WRL::ComPtr<IDxcCompiler3> m_compiler;
    Microsoft::WRL::ComPtr<IDxcIncludeHandler> m_includeHandler;
};

} // namespace caelum::shader
