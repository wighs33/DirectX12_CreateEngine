#pragma once

#include "D3D12Config.h"
#include "FluidPipelines.h"
#include "FluidScene.h"
#include "FrameConstantBuffer.h"
#include "LabValues.h"
#include "MeadowRenderer.h"

#include <DirectXMath.h>
#include <d3d12.h>
#include <wrl.h>

#include <array>
#include <cstdint>
#include <vector>

class D3D12CommandContext;

// Fluid.hlsl의 FluidConstants와 배치가 같습니다.
struct FluidConstants
{
    DirectX::XMFLOAT2 domainMin;
    DirectX::XMFLOAT2 domainSize;
    UINT gridColumns;
    UINT gridRows;
    UINT particleCount;
    UINT cellTotal;
    float kernelRadius;
    float particleVolume;
    float gravity;
    float timeStep;
    DirectX::XMFLOAT2 bedOrigin;
    float bedSpacing;
    UINT bedColumns;
    UINT bedRows;
    UINT boundaryFlags;
    float viscosity;
    float friction;
    float bandWidth;
    float bandRate;
    float foamDecay;
    UINT stoneCount;
    UINT surfaceColumns;
    UINT surfaceRows;
    float surfaceSpacing;
    UINT flowColumns;
    DirectX::XMFLOAT4 stones[16];
    DirectX::XMFLOAT4 flowSpeeds[32];
};
static_assert(sizeof(FluidConstants) == 880, "Fluid.hlsl의 FluidConstants와 크기가 같아야 합니다.");

// 여울의 물을 얕은 물 입자(Shallow Water SPH)로 흘립니다.
// 입자와 이웃 찾기 칸, 수면 격자를 GPU 전용 Buffer에 두고, Frame마다 Compute Shader로 몇 걸음씩 옮깁니다.
// 걸음마다 입자를 칸 순서로 늘어세워(Counting Sort) 주변 3x3칸의 입자만 이웃으로 봅니다.
// 다 옮긴 뒤 수면 격자를 채우면 초원의 가까운 패스가 그 격자를 이어 물을 그립니다.
class FluidSimulation final
{
public:
    // 한 걸음의 시간(초)입니다. 흐른 시간이 이만큼 쌓일 때마다 한 걸음씩 갑니다.
    static constexpr float TimeStep = 1.0f / 120.0f;
    // 한 Frame에 가는 가장 많은 걸음 수입니다. Frame이 이보다 느리면 물이 느리게 흐릅니다.
    static constexpr UINT MaxSubsteps = 4;
    // 칸 시작 자리를 한 Thread Group으로 구하므로 칸 수는 1024 x 8을 넘지 못합니다.
    static constexpr UINT MaxCells = 8192;
    static constexpr UINT MaxBedHeights = 32768;
    static constexpr UINT MaxSurfacePoints = 32768;
    static constexpr UINT MaxStones = 8;
    static constexpr UINT MaxFlowColumns = 128;
    // 벽 시험에서 이론 값과 견주는 때(초)입니다.
    static constexpr float WallCheckSeconds = 2.5f;

    FluidSimulation() = default;
    ~FluidSimulation();

    FluidSimulation(const FluidSimulation&) = delete;
    FluidSimulation& operator=(const FluidSimulation&) = delete;

    bool Initialize(
        ID3D12Device* device,
        D3D12CommandContext& commandContext,
        const std::vector<MeadowRockDescription>& steppingStones,
        float flowRate);

    // 장면을 처음부터 다시 채웁니다. 다음 Record가 처음 입자와 바닥을 GPU로 옮깁니다.
    // Upload Buffer를 다시 쓰므로 GPU가 앞선 복사를 다 끝낸 뒤에 부릅니다.
    bool Load(FluidSceneKind kind, float flowRate);

    // 흐른 시간을 쌓아 이번 Frame에 몇 걸음 갈지 정합니다. 멈춰 있으면 쌓지 않습니다.
    void Update(float deltaTime, bool isRunning, float flowRate);

    // 이 Frame 칸이 지난번에 읽어 온 입자로 실험실의 값을 구합니다. Fence로 그 Frame이 끝난 것을 확인한 뒤에 부릅니다.
    void ReadBack(UINT frameIndex, FluidReadings& readings);

    // 이번 Frame의 걸음과 수면 격자를 기록합니다. isAllPairs이면 칸 없이 모든 입자와 견줍니다.
    void Record(ID3D12GraphicsCommandList* commandList, UINT frameIndex, bool isAllPairs);

    // 초원이 수면이나 입자를 그리는 데 필요한 값입니다. 아직 수면을 한 번도 채우지 않았으면 보이지 않습니다.
    MeadowFluidInput GetMeadowInput(bool isParticleView) const;

    FluidSceneKind GetSceneKind() const;
    const FluidScene& GetScene() const;

private:
    // GPU가 이 Frame 칸에 복사해 둔 입자가 어느 장면의 언제 것인지입니다.
    struct ReadbackInfo
    {
        std::uint64_t generation = 0;
        UINT count = 0;
        float seconds = 0.0f;
        // 그 Frame에 간 걸음 수입니다. GpuTimer가 같은 Frame 칸에서 읽는 시간과 짝입니다.
        UINT substeps = 0;
    };

    bool CreateBuffers(ID3D12Device* device);
    void WriteConstants(UINT frameIndex);
    void RecordUpload(ID3D12GraphicsCommandList* commandList);
    bool RecordSort(ID3D12GraphicsCommandList* commandList);
    bool RecordStep(ID3D12GraphicsCommandList* commandList, bool isAllPairs);
    bool RecordSurface(ID3D12GraphicsCommandList* commandList);
    bool Dispatch(ID3D12GraphicsCommandList* commandList, FluidKernel kernel, UINT groupsX, UINT groupsY = 1);
    void Transition(
        ID3D12GraphicsCommandList* commandList,
        ID3D12Resource* resource,
        D3D12_RESOURCE_STATES& state,
        D3D12_RESOURCE_STATES next);
    float GetSettleRate() const;
    UINT GetParticleCount() const;

    static constexpr UINT FrameCount = D3D12Config::FrameCount;

    FluidPipelines pipelines_;
    FrameConstantBuffer constants_{ static_cast<UINT>(sizeof(FluidConstants)) };
    std::vector<MeadowRockDescription> steppingStones_;
    FluidScene scene_;

    Microsoft::WRL::ComPtr<ID3D12Resource> particlesA_;
    Microsoft::WRL::ComPtr<ID3D12Resource> particlesB_;
    Microsoft::WRL::ComPtr<ID3D12Resource> cellCounts_;
    Microsoft::WRL::ComPtr<ID3D12Resource> cellStarts_;
    Microsoft::WRL::ComPtr<ID3D12Resource> particleCells_;
    Microsoft::WRL::ComPtr<ID3D12Resource> surfacePoints_;
    Microsoft::WRL::ComPtr<ID3D12Resource> bedHeights_;
    // 처음 입자와 바닥을 담아 두는 Upload Buffer입니다. 한 번 Map한 주소를 계속 씁니다.
    Microsoft::WRL::ComPtr<ID3D12Resource> particleUpload_;
    Microsoft::WRL::ComPtr<ID3D12Resource> bedUpload_;
    void* particleUploadData_ = nullptr;
    void* bedUploadData_ = nullptr;
    std::array<Microsoft::WRL::ComPtr<ID3D12Resource>, FrameCount> readbacks_;
    std::array<ReadbackInfo, FrameCount> readbackInfos_{};

    // Buffer마다 지금 상태입니다. 쓰임이 바뀔 때만 Barrier를 둡니다.
    D3D12_RESOURCE_STATES particlesAState_ = D3D12_RESOURCE_STATE_COMMON;
    D3D12_RESOURCE_STATES particlesBState_ = D3D12_RESOURCE_STATE_COMMON;
    D3D12_RESOURCE_STATES cellCountsState_ = D3D12_RESOURCE_STATE_COMMON;
    D3D12_RESOURCE_STATES cellStartsState_ = D3D12_RESOURCE_STATE_COMMON;
    D3D12_RESOURCE_STATES particleCellsState_ = D3D12_RESOURCE_STATE_COMMON;
    D3D12_RESOURCE_STATES surfacePointsState_ = D3D12_RESOURCE_STATE_COMMON;
    D3D12_RESOURCE_STATES bedHeightsState_ = D3D12_RESOURCE_STATE_COMMON;

    UINT gridColumns_ = 0;
    UINT gridRows_ = 0;
    UINT surfaceColumns_ = 0;
    UINT surfaceRows_ = 0;
    float flowRate_ = 0.0f;
    float accumulator_ = 0.0f;
    float seconds_ = 0.0f;
    UINT substeps_ = 0;
    std::uint64_t generation_ = 0;
    bool isUploadPending_ = false;
    bool isSurfaceDirty_ = false;
    bool hasSurface_ = false;

    // 벽 시험에서 잰 깊이의 기록입니다.
    std::vector<float> wallHistory_;
    float lastHistorySeconds_ = -1.0f;
    float wallDepthAtCheck_ = 0.0f;
    bool isWallChecked_ = false;
};
