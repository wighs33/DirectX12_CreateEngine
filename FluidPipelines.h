#pragma once

#include <d3d12.h>
#include <wrl.h>

#include <array>

// Fluid.hlsl의 Compute Shader 하나입니다.
enum class FluidKernel
{
    ClearCells,
    Count,
    Scan,
    Scatter,
    Depth,
    Force,
    DepthAllPairs,
    ForceAllPairs,
    Surface,
    Total
};

// 물 시뮬레이션의 Root Signature에 적은 칸의 순서입니다. Fluid.hlsl의 register와 짝입니다.
// Buffer는 모두 Descriptor 없이 GPU 주소를 바로 넘깁니다.
enum class FluidRootParameter : UINT
{
    // b0 : 장면과 흐름의 값.
    Constants,
    // b1 : 걸음마다 바꾸는 값 4개.
    Step,
    // u0, u1 : 입자 두 벌.
    ParticlesA,
    ParticlesB,
    // u2~u4 : 칸마다 입자 수, 칸의 시작 자리, 입자마다 든 칸.
    CellCounts,
    CellStarts,
    ParticleCells,
    // u5 : 수면 격자.
    SurfacePoints,
    // t0 : 바닥 높이 격자.
    BedHeights,
    Count
};

// 물 시뮬레이션의 Compute Root Signature와 PSO를 만들고 보관합니다.
class FluidPipelines final
{
public:
    // Step 칸에 바로 담는 32비트 값의 수입니다.
    static constexpr UINT StepValueCount = 4;

    FluidPipelines() = default;
    ~FluidPipelines() = default;

    FluidPipelines(const FluidPipelines&) = delete;
    FluidPipelines& operator=(const FluidPipelines&) = delete;

    bool Initialize(ID3D12Device* device);

    ID3D12RootSignature* GetRootSignature() const;

    // 처음 찾을 때 Shader를 컴파일해 만듭니다. 컴파일에 실패한 PSO는 다시 시도하지 않고 nullptr을 돌려줍니다.
    ID3D12PipelineState* Get(FluidKernel kernel);

private:
    static const char* GetEntryPoint(FluidKernel kernel);

    bool CreateRootSignature(ID3D12Device* device);

    static constexpr std::size_t KernelCount = static_cast<std::size_t>(FluidKernel::Total);

    ID3D12Device* device_ = nullptr;
    Microsoft::WRL::ComPtr<ID3D12RootSignature> rootSignature_;
    std::array<Microsoft::WRL::ComPtr<ID3D12PipelineState>, KernelCount> pipelines_;
    std::array<bool, KernelCount> isFailed_{};
};
