#pragma once

#include "rhi/IComputePipeline.h"
#include "rhi/RhiTypes.h"
#include <d3d12.h>
#include <wrl/client.h>
#include <cstdint>
#include <vector>

namespace caelum::rhi::dx12 {

class Dx12ComputePipeline final : public IComputePipeline {
public:
    static constexpr uint32_t kRootSlotCbv0 = 0;
    static constexpr uint32_t kRootSlotSrvBase = 1;
    static constexpr uint32_t kRootSlotUavBase = 1 + kMaxComputeSrvSlots;

    static Microsoft::WRL::ComPtr<ID3D12RootSignature> CreateStandardRootSignature(ID3D12Device* device);

    Dx12ComputePipeline(
        ID3D12Device* device,
        ID3D12RootSignature* sharedRootSig,
        const std::vector<uint8_t>& bytecode);
    ~Dx12ComputePipeline() override = default;

    Dx12ComputePipeline(const Dx12ComputePipeline&) = delete;
    Dx12ComputePipeline& operator=(const Dx12ComputePipeline&) = delete;

    ID3D12RootSignature* GetRootSignature() const { return m_rootSignature; }
    ID3D12PipelineState* GetPipelineState() const { return m_pipelineState.Get(); }

private:
    ID3D12RootSignature* m_rootSignature = nullptr;
    Microsoft::WRL::ComPtr<ID3D12PipelineState> m_pipelineState;
};

} // namespace caelum::rhi::dx12
