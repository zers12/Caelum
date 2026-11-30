#include "rhi/dx12/Dx12ComputePipeline.h"
#include "core/Win32Result.h"
#include <d3dcommon.h>
#include <array>

namespace caelum::rhi::dx12 {

Microsoft::WRL::ComPtr<ID3D12RootSignature> Dx12ComputePipeline::CreateStandardRootSignature(ID3D12Device* device) {
    std::array<D3D12_DESCRIPTOR_RANGE, kMaxComputeSrvSlots> srvRanges = {};
    for (uint32_t i = 0; i < kMaxComputeSrvSlots; ++i) {
        srvRanges[i].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
        srvRanges[i].NumDescriptors = 1;
        srvRanges[i].BaseShaderRegister = i;
        srvRanges[i].RegisterSpace = 0;
        srvRanges[i].OffsetInDescriptorsFromTableStart = 0;
    }

    std::array<D3D12_DESCRIPTOR_RANGE, kMaxComputeUavSlots> uavRanges = {};
    for (uint32_t i = 0; i < kMaxComputeUavSlots; ++i) {
        uavRanges[i].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_UAV;
        uavRanges[i].NumDescriptors = 1;
        uavRanges[i].BaseShaderRegister = i;
        uavRanges[i].RegisterSpace = 0;
        uavRanges[i].OffsetInDescriptorsFromTableStart = 0;
    }

    std::array<D3D12_ROOT_PARAMETER, 1 + kMaxComputeSrvSlots + kMaxComputeUavSlots> rootParams = {};
    rootParams[kRootSlotCbv0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
    rootParams[kRootSlotCbv0].Descriptor.ShaderRegister = 0;
    rootParams[kRootSlotCbv0].Descriptor.RegisterSpace = 0;
    rootParams[kRootSlotCbv0].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    for (uint32_t i = 0; i < kMaxComputeSrvSlots; ++i) {
        rootParams[kRootSlotSrvBase + i].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
        rootParams[kRootSlotSrvBase + i].DescriptorTable.NumDescriptorRanges = 1;
        rootParams[kRootSlotSrvBase + i].DescriptorTable.pDescriptorRanges = &srvRanges[i];
        rootParams[kRootSlotSrvBase + i].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
    }

    for (uint32_t i = 0; i < kMaxComputeUavSlots; ++i) {
        rootParams[kRootSlotUavBase + i].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
        rootParams[kRootSlotUavBase + i].DescriptorTable.NumDescriptorRanges = 1;
        rootParams[kRootSlotUavBase + i].DescriptorTable.pDescriptorRanges = &uavRanges[i];
        rootParams[kRootSlotUavBase + i].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
    }

    auto makeSampler = [](UINT reg, D3D12_FILTER filter, D3D12_TEXTURE_ADDRESS_MODE addr) {
        D3D12_STATIC_SAMPLER_DESC s = {};
        s.Filter = filter;
        s.AddressU = addr;
        s.AddressV = addr;
        s.AddressW = addr;
        s.MaxAnisotropy = 1;
        s.ComparisonFunc = D3D12_COMPARISON_FUNC_ALWAYS;
        s.BorderColor = D3D12_STATIC_BORDER_COLOR_TRANSPARENT_BLACK;
        s.MinLOD = 0.0f;
        s.MaxLOD = D3D12_FLOAT32_MAX;
        s.ShaderRegister = reg;
        s.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
        return s;
    };

    std::array<D3D12_STATIC_SAMPLER_DESC, 3> samplers = {
        makeSampler(0, D3D12_FILTER_MIN_MAG_MIP_LINEAR, D3D12_TEXTURE_ADDRESS_MODE_WRAP),
        makeSampler(1, D3D12_FILTER_MIN_MAG_MIP_LINEAR, D3D12_TEXTURE_ADDRESS_MODE_CLAMP),
        makeSampler(2, D3D12_FILTER_MIN_MAG_MIP_POINT, D3D12_TEXTURE_ADDRESS_MODE_CLAMP)
    };

    D3D12_ROOT_SIGNATURE_DESC rsDesc = {};
    rsDesc.NumParameters = static_cast<UINT>(rootParams.size());
    rsDesc.pParameters = rootParams.data();
    rsDesc.NumStaticSamplers = static_cast<UINT>(samplers.size());
    rsDesc.pStaticSamplers = samplers.data();
    rsDesc.Flags = D3D12_ROOT_SIGNATURE_FLAG_NONE;

    Microsoft::WRL::ComPtr<ID3DBlob> serialized;
    Microsoft::WRL::ComPtr<ID3DBlob> errorBlob;
    core::ThrowIfFailed(
        D3D12SerializeRootSignature(&rsDesc, D3D_ROOT_SIGNATURE_VERSION_1, &serialized, &errorBlob),
        "D3D12SerializeRootSignature");

    Microsoft::WRL::ComPtr<ID3D12RootSignature> rootSig;
    core::ThrowIfFailed(
        device->CreateRootSignature(0, serialized->GetBufferPointer(), serialized->GetBufferSize(), IID_PPV_ARGS(&rootSig)),
        "CreateRootSignature");
    return rootSig;
}

Dx12ComputePipeline::Dx12ComputePipeline(
    ID3D12Device* device,
    ID3D12RootSignature* sharedRootSig,
    const std::vector<uint8_t>& bytecode)
    : m_rootSignature(sharedRootSig) {
    D3D12_COMPUTE_PIPELINE_STATE_DESC desc = {};
    desc.pRootSignature = sharedRootSig;
    desc.CS.pShaderBytecode = bytecode.data();
    desc.CS.BytecodeLength = bytecode.size();

    core::ThrowIfFailed(
        device->CreateComputePipelineState(&desc, IID_PPV_ARGS(&m_pipelineState)),
        "CreateComputePipelineState");
}

} // namespace caelum::rhi::dx12
