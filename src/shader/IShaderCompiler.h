#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace caelum::shader {

enum class ShaderStage : uint8_t {
    Compute = 0
};

enum class ShaderTargetFormat : uint8_t {
    Dxil = 0,
    Spirv = 1
};

struct ShaderCompileRequest {
    std::filesystem::path filePath;
    std::string entryPoint;
    ShaderStage stage = ShaderStage::Compute;
    ShaderTargetFormat targetFormat = ShaderTargetFormat::Dxil;
    bool debugInfo = false;
};

struct ShaderCompileResult {
    bool success = false;
    std::vector<uint8_t> bytecode;
    std::string errorMessage;
};

class IShaderCompiler {
public:
    virtual ~IShaderCompiler() = default;

    virtual ShaderCompileResult CompileFromFile(const ShaderCompileRequest& request) const = 0;
};

std::unique_ptr<IShaderCompiler> CreateDxcCompiler();
std::filesystem::path ResolveShaderDirectory();

} // namespace caelum::shader
