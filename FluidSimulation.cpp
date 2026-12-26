#include "FluidSimulation.h"

#include "GpuBarrier.h"
#include "GpuBuffer.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

using namespace DirectX;

namespace
{
    constexpr UINT ThreadCount = 256;
    constexpr UINT SurfaceGroupSide = 8;
    // 거품이 1초에 줄어드는 비율입니다. 1초면 처음의 30%가 남습니다.
    constexpr float FoamDecay = 1.2f;
    // 벽 시험의 깊이를 몇 초까지 기록할지입니다.
    constexpr float WallHistorySeconds = 6.0f;
    constexpr UINT64 ParticleBytes = sizeof(FluidParticle);

    UINT GroupsFor(UINT count, UINT groupSize)
    {
        return (count + groupSize - 1) / groupSize;
    }

    float Smooth(float edge0, float edge1, float value)
    {
        const float t = std::clamp((value - edge0) / (edge1 - edge0), 0.0f, 1.0f);
        return t * t * (3.0f - 2.0f * t);
    }

    // 걸음마다 Root Signature에 바로 담는 값입니다. Fluid.hlsl의 FluidStepBuffer와 배치가 같습니다.
    struct StepValues
    {
        float settleRate;
        float seconds;
        UINT stepIndex;
        UINT padding;
    };
    static_assert(sizeof(StepValues) == FluidPipelines::StepValueCount * 4, "Step 칸의 값 수와 같아야 합니다.");
}

FluidSimulation::~FluidSimulation()
{
    if (particleUpload_ != nullptr && particleUploadData_ != nullptr)
    {
        particleUpload_->Unmap(0, nullptr);
    }
    if (bedUpload_ != nullptr && bedUploadData_ != nullptr)
    {
        bedUpload_->Unmap(0, nullptr);
    }
}

bool FluidSimulation::Initialize(
    ID3D12Device* device,
    D3D12CommandContext& commandContext,
    const std::vector<MeadowRockDescription>& steppingStones,
    float flowRate)
{
    steppingStones_ = steppingStones;
    return pipelines_.Initialize(device) &&
        CreateBuffers(device) &&
        constants_.EnsureCapacity(device, commandContext, 1) &&
        Load(FluidSceneKind::River, flowRate);
}

bool FluidSimulation::Load(FluidSceneKind kind, float flowRate)
{
    FluidScene scene = kind == FluidSceneKind::WallTest
        ? FluidSceneBuilder::CreateWallTest()
        : FluidSceneBuilder::CreateRiver(steppingStones_, flowRate);

    const UINT gridColumns = static_cast<UINT>(std::lround(scene.domainSize.x / scene.kernelRadius));
    const UINT gridRows = static_cast<UINT>(std::lround(scene.domainSize.y / scene.kernelRadius));
    const UINT surfaceColumns = static_cast<UINT>(std::lround(scene.domainSize.x / scene.surfaceSpacing)) + 1;
    const UINT surfaceRows = static_cast<UINT>(std::lround(scene.domainSize.y / scene.surfaceSpacing)) + 1;
    const bool fits =
        !scene.particles.empty() &&
        scene.particles.size() <= FluidSceneBuilder::MaxParticles &&
        gridColumns * gridRows <= MaxCells &&
        // 이웃 찾기는 한 칸 밖까지 보므로, 이어 붙인 축은 세 칸 이상이어야 같은 칸을 두 번 세지 않습니다.
        gridColumns >= 3 && gridRows >= 3 &&
        scene.bed.heights.size() <= MaxBedHeights &&
        static_cast<std::size_t>(surfaceColumns) * surfaceRows <= MaxSurfacePoints &&
        scene.stones.size() <= MaxStones * 2 &&
        scene.crossSections.size() <= MaxFlowColumns;
    if (!fits)
    {
        std::fprintf(stderr, "물 장면이 GPU Buffer에 담을 수 있는 크기를 넘습니다.\n");
        return false;
    }

    scene_ = std::move(scene);
    gridColumns_ = gridColumns;
    gridRows_ = gridRows;
    surfaceColumns_ = surfaceColumns;
    surfaceRows_ = surfaceRows;
    flowRate_ = flowRate;
    std::memcpy(particleUploadData_, scene_.particles.data(), scene_.particles.size() * sizeof(FluidParticle));
    std::memcpy(bedUploadData_, scene_.bed.heights.data(), scene_.bed.heights.size() * sizeof(float));

    isUploadPending_ = true;
    hasSurface_ = false;
    accumulator_ = 0.0f;
    seconds_ = 0.0f;
    substeps_ = 0;
    ++generation_;
    wallHistory_.clear();
    lastHistorySeconds_ = -1.0f;
    wallDepthAtCheck_ = 0.0f;
    isWallChecked_ = false;

    std::printf(
        "물 장면 %s : 입자 %zu개, 물 %.2f m3, 입자 하나 %.2f L, 칸 %ux%u\n",
        kind == FluidSceneKind::WallTest ? "벽 시험" : "여울",
        scene_.particles.size(),
        scene_.GetWaterVolume(),
        scene_.particleVolume * 1000.0f,
        gridColumns_,
        gridRows_);
    return true;
}

void FluidSimulation::Update(float deltaTime, bool isRunning, float flowRate)
{
    flowRate_ = flowRate;
    if (!isRunning)
    {
        accumulator_ = 0.0f;
        substeps_ = 0;
        return;
    }
    // 창을 끌거나 멈췄다 돌아온 긴 Frame은 한꺼번에 따라잡지 않습니다.
    accumulator_ += (std::min)(deltaTime, 0.25f);
    substeps_ = (std::min)(static_cast<UINT>(accumulator_ / TimeStep), MaxSubsteps);
    accumulator_ -= static_cast<float>(substeps_) * TimeStep;
    accumulator_ = (std::min)(accumulator_, TimeStep);
}

void FluidSimulation::ReadBack(UINT frameIndex, FluidReadings& readings)
{
    readings.particleCount = GetParticleCount();
    readings.seconds = seconds_;
    readings.particleLiters = scene_.particleVolume * 1000.0f;
    readings.waterVolume = scene_.GetWaterVolume();
    readings.isWallTest = scene_.kind == FluidSceneKind::WallTest;
    readings.wallTheory = readings.isWallTest
        ? FluidSceneBuilder::CalculateWallDepth(scene_.testDepth, scene_.testSpeed)
        : 0.0f;

    ReadbackInfo& info = readbackInfos_[frameIndex];
    readings.substeps = info.substeps;
    if (info.generation == generation_ && info.count > 0)
    {
        const D3D12_RANGE readRange{ 0, static_cast<SIZE_T>(info.count * ParticleBytes) };
        void* mapped = nullptr;
        if (SUCCEEDED(readbacks_[frameIndex]->Map(0, &readRange, &mapped)))
        {
            const FluidParticle* const particles = static_cast<const FluidParticle*>(mapped);
            double neighborSum = 0.0;
            float mostNeighbors = 0.0f;
            float fastest = 0.0f;
            double zoneDepth = 0.0;
            UINT zoneCount = 0;
            for (UINT index = 0; index < info.count; ++index)
            {
                const FluidParticle& particle = particles[index];
                neighborSum += particle.neighbors;
                mostNeighbors = (std::max)(mostNeighbors, particle.neighbors);
                fastest = (std::max)(fastest, std::sqrt(
                    particle.velocity.x * particle.velocity.x + particle.velocity.y * particle.velocity.y));
                if (particle.position.x >= scene_.measureFrom && particle.position.x <= scene_.measureTo)
                {
                    zoneDepth += particle.depth;
                    ++zoneCount;
                }
            }
            const D3D12_RANGE writtenRange{ 0, 0 };
            readbacks_[frameIndex]->Unmap(0, &writtenRange);

            readings.meanNeighbors = static_cast<float>(neighborSum / info.count);
            readings.maxNeighbors = mostNeighbors;
            readings.maxSpeed = fastest;
            if (readings.isWallTest && zoneCount > 0)
            {
                readings.wallDepth = static_cast<float>(zoneDepth / zoneCount);
                if (info.seconds > lastHistorySeconds_ && info.seconds <= WallHistorySeconds)
                {
                    wallHistory_.push_back(readings.wallDepth);
                    lastHistorySeconds_ = info.seconds;
                }
                if (!isWallChecked_ && info.seconds >= WallCheckSeconds)
                {
                    isWallChecked_ = true;
                    wallDepthAtCheck_ = readings.wallDepth;
                    std::printf(
                        "벽 시험 %.2f초 : 벽 앞 깊이 %.4f m, 이론 %.4f m\n",
                        info.seconds,
                        wallDepthAtCheck_,
                        readings.wallTheory);
                }
            }
        }
        info.count = 0;
    }
    readings.wallHistory = wallHistory_;
    readings.wallHistorySeconds = WallHistorySeconds;
    readings.wallDepthAtCheck = wallDepthAtCheck_;
    readings.isWallChecked = isWallChecked_;
    readings.wallCheckSeconds = WallCheckSeconds;
}

void FluidSimulation::Record(ID3D12GraphicsCommandList* commandList, UINT frameIndex, bool isAllPairs)
{
    WriteConstants(frameIndex);
    if (isUploadPending_)
    {
        RecordUpload(commandList);
    }

    Transition(commandList, particlesA_.Get(), particlesAState_, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
    Transition(commandList, particlesB_.Get(), particlesBState_, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
    Transition(commandList, cellCounts_.Get(), cellCountsState_, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
    Transition(commandList, cellStarts_.Get(), cellStartsState_, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
    Transition(commandList, particleCells_.Get(), particleCellsState_, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
    Transition(commandList, surfacePoints_.Get(), surfacePointsState_, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);

    commandList->SetComputeRootSignature(pipelines_.GetRootSignature());
    commandList->SetComputeRootConstantBufferView(
        static_cast<UINT>(FluidRootParameter::Constants),
        constants_.GetGpuAddress(frameIndex, 0));
    const struct
    {
        FluidRootParameter parameter;
        ID3D12Resource* buffer;
    } unorderedBuffers[] =
    {
        { FluidRootParameter::ParticlesA, particlesA_.Get() },
        { FluidRootParameter::ParticlesB, particlesB_.Get() },
        { FluidRootParameter::CellCounts, cellCounts_.Get() },
        { FluidRootParameter::CellStarts, cellStarts_.Get() },
        { FluidRootParameter::ParticleCells, particleCells_.Get() },
        { FluidRootParameter::SurfacePoints, surfacePoints_.Get() }
    };
    for (const auto& unordered : unorderedBuffers)
    {
        commandList->SetComputeRootUnorderedAccessView(
            static_cast<UINT>(unordered.parameter),
            unordered.buffer->GetGPUVirtualAddress());
    }
    commandList->SetComputeRootShaderResourceView(
        static_cast<UINT>(FluidRootParameter::BedHeights),
        bedHeights_->GetGPUVirtualAddress());

    bool isRecorded = true;
    for (UINT step = 0; step < substeps_ && isRecorded; ++step)
    {
        const StepValues values{ GetSettleRate(), seconds_, step, 0 };
        commandList->SetComputeRoot32BitConstants(
            static_cast<UINT>(FluidRootParameter::Step),
            FluidPipelines::StepValueCount,
            &values,
            0);
        isRecorded = RecordSort(commandList) && RecordStep(commandList, isAllPairs);
        seconds_ += TimeStep;
    }
    // 걸음이 없던 Frame에는 수면을 다시 채우지 않습니다. 처음 올린 뒤에는 걸음이 없어도 한 번 채웁니다.
    if (isRecorded && (substeps_ > 0 || isSurfaceDirty_))
    {
        if (substeps_ == 0)
        {
            isRecorded = RecordSort(commandList);
        }
        if (isRecorded && RecordSurface(commandList))
        {
            isSurfaceDirty_ = false;
            hasSurface_ = true;
        }
    }
    const UINT substeps = substeps_;
    substeps_ = 0;

    // 초원의 Vertex Shader가 입자와 수면을 읽고, 실험실이 입자를 CPU로 읽어 갑니다.
    Transition(
        commandList,
        particlesA_.Get(),
        particlesAState_,
        D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_COPY_SOURCE);
    const UINT count = GetParticleCount();
    commandList->CopyBufferRegion(readbacks_[frameIndex].Get(), 0, particlesA_.Get(), 0, count * ParticleBytes);
    readbackInfos_[frameIndex] = ReadbackInfo{ generation_, count, seconds_, substeps };
    Transition(
        commandList,
        surfacePoints_.Get(),
        surfacePointsState_,
        D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
}

MeadowFluidInput FluidSimulation::GetMeadowInput(bool isParticleView) const
{
    MeadowFluidInput input;
    input.isVisible = hasSurface_;
    input.isParticleView = isParticleView;
    input.surfacePoints = surfacePoints_->GetGPUVirtualAddress();
    input.particles = particlesA_->GetGPUVirtualAddress();
    input.particleCount = GetParticleCount();
    input.surfaceColumns = surfaceColumns_;
    input.surfaceRows = surfaceRows_;
    input.surfaceSpacing = scene_.surfaceSpacing;
    input.center = scene_.section.GetCenter();
    input.axis = scene_.section.GetAxis();
    input.domainMin = scene_.domainMin;
    input.domainSize = scene_.domainSize;
    input.drawHeight = scene_.drawHeight;
    input.edgeFade = scene_.edgeFade;
    input.hidesMeadowWater = scene_.hidesMeadowWater;
    return input;
}

FluidSceneKind FluidSimulation::GetSceneKind() const
{
    return scene_.kind;
}

const FluidScene& FluidSimulation::GetScene() const
{
    return scene_;
}

bool FluidSimulation::CreateBuffers(ID3D12Device* device)
{
    const UINT64 particleSize = FluidSceneBuilder::MaxParticles * ParticleBytes;
    const bool isCreated =
        GpuBuffer::CreateUnordered(device, particleSize, particlesA_) &&
        GpuBuffer::CreateUnordered(device, particleSize, particlesB_) &&
        GpuBuffer::CreateUnordered(device, MaxCells * sizeof(UINT), cellCounts_) &&
        GpuBuffer::CreateUnordered(device, MaxCells * sizeof(UINT), cellStarts_) &&
        GpuBuffer::CreateUnordered(device, FluidSceneBuilder::MaxParticles * sizeof(UINT) * 2, particleCells_) &&
        GpuBuffer::CreateUnordered(device, MaxSurfacePoints * sizeof(FluidSurfacePoint), surfacePoints_) &&
        GpuBuffer::CreateUnordered(device, MaxBedHeights * sizeof(float), bedHeights_) &&
        GpuBuffer::CreateUpload(device, particleSize, particleUpload_) &&
        GpuBuffer::CreateUpload(device, MaxBedHeights * sizeof(float), bedUpload_);
    if (!isCreated)
    {
        return false;
    }
    for (auto& readback : readbacks_)
    {
        if (!GpuBuffer::CreateReadback(device, particleSize, readback))
        {
            return false;
        }
    }

    // CPU는 Upload Buffer에 쓰기만 하므로 읽을 범위는 비워 둡니다.
    const D3D12_RANGE readRange{ 0, 0 };
    if (FAILED(particleUpload_->Map(0, &readRange, &particleUploadData_)) ||
        FAILED(bedUpload_->Map(0, &readRange, &bedUploadData_)))
    {
        std::fprintf(stderr, "물 시뮬레이션의 Upload Buffer를 Map하지 못했습니다.\n");
        return false;
    }
    return true;
}

void FluidSimulation::WriteConstants(UINT frameIndex)
{
    FluidConstants constants{};
    constants.domainMin = scene_.domainMin;
    constants.domainSize = scene_.domainSize;
    constants.gridColumns = gridColumns_;
    constants.gridRows = gridRows_;
    constants.particleCount = GetParticleCount();
    constants.cellTotal = gridColumns_ * gridRows_;
    constants.kernelRadius = scene_.kernelRadius;
    constants.particleVolume = scene_.particleVolume;
    constants.gravity = FluidSceneBuilder::Gravity;
    constants.timeStep = TimeStep;
    constants.bedOrigin = scene_.bed.origin;
    constants.bedSpacing = scene_.bed.spacing;
    constants.bedColumns = static_cast<UINT>(scene_.bed.columns);
    constants.bedRows = static_cast<UINT>(scene_.bed.rows);
    constants.boundaryFlags = scene_.boundaryFlags;
    constants.viscosity = scene_.viscosity;
    constants.friction = scene_.friction;
    constants.bandWidth = scene_.bandWidth;
    constants.bandRate = scene_.bandRate;
    constants.foamDecay = FoamDecay;
    constants.stoneCount = static_cast<UINT>(scene_.stones.size() / 2);
    constants.surfaceColumns = surfaceColumns_;
    constants.surfaceRows = surfaceRows_;
    constants.surfaceSpacing = scene_.surfaceSpacing;
    std::copy(scene_.stones.begin(), scene_.stones.end(), constants.stones);

    // 흐름 속도를 float4 한 칸에 넷씩 담습니다.
    const std::vector<float> speeds = FluidSceneBuilder::CalculateFlowSpeeds(scene_, flowRate_);
    constants.flowColumns = static_cast<UINT>((std::max)(speeds.size(), static_cast<std::size_t>(1)));
    float* const packed = &constants.flowSpeeds[0].x;
    std::copy(speeds.begin(), speeds.end(), packed);
    constants_.Write(frameIndex, 0, &constants);
}

void FluidSimulation::RecordUpload(ID3D12GraphicsCommandList* commandList)
{
    Transition(commandList, particlesA_.Get(), particlesAState_, D3D12_RESOURCE_STATE_COPY_DEST);
    commandList->CopyBufferRegion(
        particlesA_.Get(),
        0,
        particleUpload_.Get(),
        0,
        GetParticleCount() * ParticleBytes);
    Transition(commandList, bedHeights_.Get(), bedHeightsState_, D3D12_RESOURCE_STATE_COPY_DEST);
    commandList->CopyBufferRegion(
        bedHeights_.Get(),
        0,
        bedUpload_.Get(),
        0,
        scene_.bed.heights.size() * sizeof(float));
    Transition(commandList, bedHeights_.Get(), bedHeightsState_, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
    isUploadPending_ = false;
    isSurfaceDirty_ = true;
}

bool FluidSimulation::RecordSort(ID3D12GraphicsCommandList* commandList)
{
    const UINT count = GetParticleCount();
    if (!Dispatch(commandList, FluidKernel::ClearCells, GroupsFor(gridColumns_ * gridRows_, ThreadCount)))
    {
        return false;
    }
    GpuBarrier::Unordered(commandList);
    if (!Dispatch(commandList, FluidKernel::Count, GroupsFor(count, ThreadCount)))
    {
        return false;
    }
    GpuBarrier::Unordered(commandList);
    if (!Dispatch(commandList, FluidKernel::Scan, 1))
    {
        return false;
    }
    GpuBarrier::Unordered(commandList);
    if (!Dispatch(commandList, FluidKernel::Scatter, GroupsFor(count, ThreadCount)))
    {
        return false;
    }
    GpuBarrier::Unordered(commandList);
    return true;
}

bool FluidSimulation::RecordStep(ID3D12GraphicsCommandList* commandList, bool isAllPairs)
{
    const UINT groups = GroupsFor(GetParticleCount(), ThreadCount);
    if (!Dispatch(commandList, isAllPairs ? FluidKernel::DepthAllPairs : FluidKernel::Depth, groups))
    {
        return false;
    }
    GpuBarrier::Unordered(commandList);
    if (!Dispatch(commandList, isAllPairs ? FluidKernel::ForceAllPairs : FluidKernel::Force, groups))
    {
        return false;
    }
    GpuBarrier::Unordered(commandList);
    return true;
}

bool FluidSimulation::RecordSurface(ID3D12GraphicsCommandList* commandList)
{
    if (!Dispatch(
            commandList,
            FluidKernel::Surface,
            GroupsFor(surfaceColumns_, SurfaceGroupSide),
            GroupsFor(surfaceRows_, SurfaceGroupSide)))
    {
        return false;
    }
    GpuBarrier::Unordered(commandList);
    return true;
}

bool FluidSimulation::Dispatch(
    ID3D12GraphicsCommandList* commandList,
    FluidKernel kernel,
    UINT groupsX,
    UINT groupsY)
{
    ID3D12PipelineState* const pipeline = pipelines_.Get(kernel);
    if (pipeline == nullptr)
    {
        return false;
    }
    commandList->SetPipelineState(pipeline);
    commandList->Dispatch(groupsX, groupsY, 1);
    return true;
}

void FluidSimulation::Transition(
    ID3D12GraphicsCommandList* commandList,
    ID3D12Resource* resource,
    D3D12_RESOURCE_STATES& state,
    D3D12_RESOURCE_STATES next)
{
    if (state == next)
    {
        return;
    }
    GpuBarrier::Transition(commandList, resource, state, next);
    state = next;
}

float FluidSimulation::GetSettleRate() const
{
    if (scene_.settleSeconds <= 0.0f)
    {
        return 0.0f;
    }
    return scene_.settleRate * (1.0f - Smooth(0.0f, scene_.settleSeconds, seconds_));
}

UINT FluidSimulation::GetParticleCount() const
{
    return static_cast<UINT>(scene_.particles.size());
}
