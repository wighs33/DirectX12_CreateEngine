#include "MeadowRenderer.h"

#include "Camera.h"
#include "D3D12CommandContext.h"
#include "MeadowLayout.h"
#include "MeadowSunlight.h"
#include "MeadowTerrain.h"
#include "MeadowWorld.h"
#include "RenderStatistics.h"
#include "TextureHeap.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <limits>

using namespace DirectX;

namespace
{
    // 웹 원본의 공기, 바람, 물의 값입니다.
    constexpr float AirDensity = 1.0f / 420.0f;
    constexpr XMFLOAT2 Wind{ 0.75f, 0.35f };
    constexpr float WaterLevel = 0.0f;

    // 먼 패스는 엔진의 Far 평면보다 조금 앞(90%)에서 시작해 겹치는 곳에 틈이 없게 합니다.
    constexpr float FarPassOverlap = 0.9f;
    // 먼 패스의 Far 평면입니다. 먼 산은 2.6km까지 있습니다.
    constexpr float FarPassDistance = 8000.0f;
    // 풀이 보이는 가장 먼 거리입니다. 먼 패스가 이보다 가까이서 시작하면 풀도 그립니다.
    constexpr float GrassReach = 55.0f;

    // 웹 원본 '높음' 품질의 풀 수입니다. 그보다 적게 그리는 만큼 풀잎을 넓힙니다.
    constexpr float FullNearGrassCount = 520000.0f;
    constexpr float FullFarGrassCount = 170000.0f;

    // 풀잎 하나의 삼각형 수와, 깃발과 상자의 정점 수입니다.
    constexpr UINT BladeTriangleCount = 7;
    constexpr UINT FlagVertexCount = 16 * 6 * 6;
    constexpr UINT BoxVertexCount = 36;
    constexpr UINT QuadVertexCount = 6;

    // 깃발은 깃대 끝에서 6cm 옆에 달려 0.4라디안 돌아 있습니다.
    constexpr float FlagOffset = 0.06f;
    constexpr float FlagYaw = 0.4f;

    // 입자 보기에서 점 하나의 반지름(m)입니다.
    constexpr float FluidParticleRadius = 0.035f;
}

bool MeadowRenderer::Initialize(
    ID3D12Device* device,
    D3D12CommandContext& commandContext,
    TextureHeap& textureHeap)
{
    const auto start = std::chrono::steady_clock::now();

    // 만든 CPU 데이터는 GPU에 올리고 나면 함수를 나가며 사라집니다.
    MeadowWorld world;
    world.Generate();
    space_ = MeadowSpace(static_cast<float>(
        MeadowTerrain::GetHeight(MeadowLayout::Stage.x, MeadowLayout::Stage.z)));
    flagPosition_ = XMFLOAT3(world.flagPole.x + FlagOffset, world.flagPole.y, world.flagPole.z);
    steppingStones_ = world.steppingStones;

    const bool isReady =
        resources_.Initialize(device, commandContext, textureHeap, world) &&
        pipelines_.Initialize(device) &&
        sunShadowMap_.Initialize(device, textureHeap, ShadowResolution) &&
        constants_.EnsureCapacity(device, commandContext, static_cast<std::size_t>(Pass::Count));

    const auto end = std::chrono::steady_clock::now();
    buildMilliseconds_ = std::chrono::duration<float, std::milli>(end - start).count();
    return isReady;
}

void MeadowRenderer::Update(float deltaTime)
{
    time_ += deltaTime;
}

void MeadowRenderer::BeginFrame(UINT frameIndex, const MeadowFrameInput& input)
{
    sampleCount_ = input.sampleCount;
    renderTargetFormat_ = input.renderTargetFormat;
    engineShadowSlot_ = input.engineShadowSlot;
    isDepthSplit_ = input.isDepthSplit;
    fluid_ = input.fluid;

    const Camera& camera = *input.camera;
    const XMMATRIX view = camera.GetViewMatrix();
    const XMMATRIX projection = camera.GetProjectionMatrix();
    const XMMATRIX meadowToEngine = space_.GetMeadowToEngine();
    const XMMATRIX meadowToView = XMMatrixMultiply(meadowToEngine, view);

    // 왼손 좌표계의 View 행렬은 세 열이 카메라의 오른쪽, 위쪽, 앞쪽입니다.
    XMFLOAT4X4 viewValues;
    XMStoreFloat4x4(&viewValues, view);
    const XMFLOAT3 right = MeadowSpace::ToMeadowDirection(
        XMFLOAT3(viewValues._11, viewValues._21, viewValues._31));
    const XMFLOAT3 up = MeadowSpace::ToMeadowDirection(
        XMFLOAT3(viewValues._12, viewValues._22, viewValues._32));
    const XMFLOAT3 forward = MeadowSpace::ToMeadowDirection(
        XMFLOAT3(viewValues._13, viewValues._23, viewValues._33));
    const XMFLOAT3 cameraPosition = space_.ToMeadowPosition(camera.GetPosition());

    const MeadowSunlight sunlight = MeadowSunlight::FromEngineLight(input.lightDirection);
    const float groundHeight = (std::max)(
        static_cast<float>(MeadowTerrain::GetHeight(cameraPosition.x, cameraPosition.z)),
        WaterLevel - 0.35f);
    sunCamera_.Update(cameraPosition, forward, groundHeight, sunlight.direction, ShadowResolution);

    MeadowFrameConstants shared{};
    XMStoreFloat4x4(
        &shared.sunViewProjection,
        XMMatrixTranspose(sunCamera_.GetViewProjectionMatrix()));
    // 초원 좌표 -> 엔진 좌표 -> 엔진의 빛에서 본 자리입니다.
    XMStoreFloat4x4(
        &shared.engineShadowMatrix,
        XMMatrixTranspose(XMMatrixMultiply(
            meadowToEngine,
            XMLoadFloat4x4(&input.engineShadowViewProjection))));
    shared.cameraPosition = cameraPosition;
    shared.time = time_;
    shared.cameraRight = right;
    // 잎을 65%만 그리는 만큼 잎을 크게 그립니다.
    shared.leafScale = 1.0f / std::sqrt(static_cast<float>(MeadowWorld::LeafShare));
    shared.cameraUp = up;
    shared.airDensity = AirDensity;
    shared.cameraForward = forward;
    shared.sunDirection = sunlight.direction;
    shared.waterLevel = WaterLevel;
    shared.sunColor = sunlight.sunColor;
    shared.halfSize = static_cast<float>(MeadowTerrain::HalfSize);
    shared.skyColor = sunlight.skyColor;
    shared.mapResolution = static_cast<float>(MeadowTerrain::MapResolution);
    shared.airColor = sunlight.airColor;
    shared.sunShadowTexel = 1.0f / static_cast<float>(ShadowResolution);
    shared.zenithColor = sunlight.zenithColor;
    shared.engineShadowTexel = 1.0f / static_cast<float>((std::max)(input.engineShadowResolution, 1u));
    shared.horizonColor = sunlight.horizonColor;
    shared.engineShadowFilter = input.engineShadowFilter != 0 ? 1.0f : 0.0f;
    shared.wind = Wind;
    shared.fluidFrame = XMFLOAT4(fluid_.center.x, fluid_.center.y, fluid_.axis.x, fluid_.axis.y);
    shared.fluidHalfSize = fluid_.isVisible && fluid_.hidesMeadowWater
        ? XMFLOAT2(fluid_.domainSize.x * 0.5f, fluid_.domainSize.y * 0.5f)
        : XMFLOAT2(0.0f, 0.0f);

    // 가까운 패스는 엔진의 Projection을 그대로 써서 엔진의 깊이와 견줄 수 있습니다.
    WritePass(
        frameIndex,
        Pass::Near,
        shared,
        XMMatrixMultiply(meadowToView, projection),
        -(std::numeric_limits<float>::max)());

    // 먼 패스는 같은 Projection에서 깊이 범위(Near, Far 평면)만 바꿉니다. 화면의 자리는 그대로입니다.
    const float engineFar = camera.GetFarPlane();
    const float farNear = engineFar * FarPassOverlap;
    const float farFar = (std::max)(FarPassDistance, engineFar * 2.0f);
    XMFLOAT4X4 farProjection;
    XMStoreFloat4x4(&farProjection, projection);
    if (camera.IsOrthographic())
    {
        farProjection._33 = 1.0f / (farFar - farNear);
        farProjection._43 = -farNear / (farFar - farNear);
    }
    else
    {
        farProjection._33 = farFar / (farFar - farNear);
        farProjection._43 = -farNear * farFar / (farFar - farNear);
    }
    WritePass(
        frameIndex,
        Pass::Far,
        shared,
        XMMatrixMultiply(meadowToView, XMLoadFloat4x4(&farProjection)),
        engineFar);
    isGrassInFarPass_ = farNear < GrassReach;

    // 그림자 패스의 잎은 해를 바라보도록 해에서 본 오른쪽과 위쪽으로 펼칩니다.
    MeadowFrameConstants shadow = shared;
    shadow.cameraRight = sunCamera_.GetRight();
    shadow.cameraUp = sunCamera_.GetUp();
    WritePass(
        frameIndex,
        Pass::Shadow,
        shadow,
        sunCamera_.GetViewProjectionMatrix(),
        -(std::numeric_limits<float>::max)());
}

void MeadowRenderer::RenderShadow(
    ID3D12GraphicsCommandList* commandList,
    UINT frameIndex,
    const TextureHeap& textureHeap,
    RenderStatistics& statistics)
{
    // 나무와 바위, 잎, 건물이 그림자를 드리웁니다. 땅과 풀은 그림자를 받기만 합니다.
    sunShadowMap_.BeginWrite(commandList);
    BindPass(commandList, frameIndex, Pass::Shadow, textureHeap);
    DrawMesh(commandList, MeadowPipeline::ShadowMesh, MeadowMeshId::Trunks, statistics);
    DrawMesh(commandList, MeadowPipeline::ShadowMesh, MeadowMeshId::Rocks, statistics);
    const MeadowResources::Instances& leaves = resources_.GetInstances(MeadowInstanceId::Leaves);
    DrawGenerated(
        commandList,
        MeadowPipeline::ShadowLeaf,
        QuadVertexCount,
        MeadowInstanceId::Leaves,
        leaves.count,
        statistics);
    const MeadowResources::Instances& bricks = resources_.GetInstances(MeadowInstanceId::Bricks);
    DrawGenerated(
        commandList,
        MeadowPipeline::ShadowBrick,
        BoxVertexCount,
        MeadowInstanceId::Bricks,
        bricks.count,
        statistics);
    sunShadowMap_.EndWrite(commandList);
}

void MeadowRenderer::RenderFar(
    ID3D12GraphicsCommandList* commandList,
    UINT frameIndex,
    const TextureHeap& textureHeap,
    RenderStatistics& statistics)
{
    BindPass(commandList, frameIndex, Pass::Far, textureHeap);
    DrawSolids(commandList, isGrassInFarPass_, statistics);
    // 하늘은 불투명한 것을 다 그린 뒤 빈 곳만 칠하고, 반투명한 물은 맨 나중에 섞습니다.
    DrawGenerated(commandList, MeadowPipeline::Sky, 3, MeadowInstanceId::Count, 1, statistics);
    DrawGenerated(commandList, MeadowPipeline::Water, QuadVertexCount, MeadowInstanceId::Count, 1, statistics);
    DrawFluid(commandList, statistics);
}

void MeadowRenderer::RenderNear(
    ID3D12GraphicsCommandList* commandList,
    UINT frameIndex,
    const TextureHeap& textureHeap,
    RenderStatistics& statistics)
{
    BindPass(commandList, frameIndex, Pass::Near, textureHeap);
    DrawSolids(commandList, true, statistics);
    // 깊이를 나누지 않으면 하늘도 이 패스에서 그립니다. Far 평면 너머는 하늘만 남습니다.
    if (!isDepthSplit_)
    {
        DrawGenerated(commandList, MeadowPipeline::Sky, 3, MeadowInstanceId::Count, 1, statistics);
    }
    DrawGenerated(commandList, MeadowPipeline::Water, QuadVertexCount, MeadowInstanceId::Count, 1, statistics);
    DrawFluid(commandList, statistics);
}

float MeadowRenderer::GetBuildMilliseconds() const
{
    return buildMilliseconds_;
}

const std::vector<MeadowRockDescription>& MeadowRenderer::GetSteppingStones() const
{
    return steppingStones_;
}

const MeadowSpace& MeadowRenderer::GetSpace() const
{
    return space_;
}

void MeadowRenderer::BindPass(
    ID3D12GraphicsCommandList* commandList,
    UINT frameIndex,
    Pass pass,
    const TextureHeap& textureHeap) const
{
    commandList->SetGraphicsRootSignature(pipelines_.GetRootSignature());
    ID3D12DescriptorHeap* const descriptorHeaps[] = { textureHeap.GetHeap() };
    commandList->SetDescriptorHeaps(_countof(descriptorHeaps), descriptorHeaps);
    commandList->SetGraphicsRootConstantBufferView(
        static_cast<UINT>(MeadowRootParameter::Frame),
        constants_.GetGpuAddress(frameIndex, static_cast<std::size_t>(pass)));
    commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    // 그림자 패스는 지금 쓰고 있는 초원의 그림자 맵을 읽으면 안 되므로 지도를 연결하지 않습니다.
    if (pass == Pass::Shadow)
    {
        return;
    }

    const struct
    {
        MeadowRootParameter parameter;
        UINT slot;
    } tables[] =
    {
        { MeadowRootParameter::HeightMap, resources_.GetMapSlot(MeadowMapId::Height) },
        { MeadowRootParameter::KindMap, resources_.GetMapSlot(MeadowMapId::Kind) },
        { MeadowRootParameter::ColorMap, resources_.GetMapSlot(MeadowMapId::Color) },
        { MeadowRootParameter::SunShadowMap, sunShadowMap_.GetDescriptorSlot() },
        { MeadowRootParameter::EngineShadowMap, engineShadowSlot_ }
    };
    for (const auto& table : tables)
    {
        commandList->SetGraphicsRootDescriptorTable(
            static_cast<UINT>(table.parameter),
            textureHeap.GetGpuHandle(table.slot));
    }
}

void MeadowRenderer::DrawSolids(
    ID3D12GraphicsCommandList* commandList,
    bool isGrassIncluded,
    RenderStatistics& statistics)
{
    DrawMesh(commandList, MeadowPipeline::Terrain, MeadowMeshId::Ground, statistics);
    DrawMesh(commandList, MeadowPipeline::DistantRing, MeadowMeshId::DistantRing, statistics);
    DrawMesh(commandList, MeadowPipeline::Bark, MeadowMeshId::Trunks, statistics);
    DrawMesh(commandList, MeadowPipeline::Bark, MeadowMeshId::Rocks, statistics);

    const MeadowResources::Instances& bricks = resources_.GetInstances(MeadowInstanceId::Bricks);
    DrawGenerated(
        commandList,
        MeadowPipeline::Brick,
        BoxVertexCount,
        MeadowInstanceId::Bricks,
        bricks.count,
        statistics);

    const float flagValues[MeadowPipelines::DrawValueCount] =
    {
        flagPosition_.x, flagPosition_.y, flagPosition_.z, FlagYaw, 0.0f, 0.0f, 0.0f, 0.0f
    };
    commandList->SetGraphicsRoot32BitConstants(
        static_cast<UINT>(MeadowRootParameter::Draw),
        MeadowPipelines::DrawValueCount,
        flagValues,
        0);
    DrawGenerated(commandList, MeadowPipeline::Flag, FlagVertexCount, MeadowInstanceId::Count, 1, statistics);

    if (isGrassIncluded)
    {
        // 가까운 풀은 36m 타일을 카메라 주변 18m 안에, 먼 풀은 112m 타일을 11~55m 사이에 깝니다.
        // 값 : 타일 크기, 사라지기 시작하는 거리, 다 사라지는 거리, 안쪽 빈 반지름, 풀잎 너비, 높이, 거리마다 넓히는 비율.
        const MeadowResources::Instances& nearGrass = resources_.GetInstances(MeadowInstanceId::NearGrass);
        const MeadowResources::Instances& farGrass = resources_.GetInstances(MeadowInstanceId::FarGrass);
        const float nearValues[MeadowPipelines::DrawValueCount] =
        {
            36.0f, 12.5f, 17.8f, 0.0f,
            0.03f * std::sqrt(FullNearGrassCount / static_cast<float>(nearGrass.count)), 0.46f, 0.01f, 0.0f
        };
        const float farValues[MeadowPipelines::DrawValueCount] =
        {
            112.0f, 40.0f, 55.0f, 11.5f,
            0.055f * std::sqrt(FullFarGrassCount / static_cast<float>(farGrass.count)), 0.5f, 0.012f, 0.0f
        };
        DrawGrass(commandList, MeadowInstanceId::NearGrass, nearValues, statistics);
        DrawGrass(commandList, MeadowInstanceId::FarGrass, farValues, statistics);

        // 꽃은 40m 타일을 카메라 주변 20m 안에 깝니다.
        const float flowerValues[MeadowPipelines::DrawValueCount] =
        {
            40.0f, 14.0f, 19.5f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f
        };
        commandList->SetGraphicsRoot32BitConstants(
            static_cast<UINT>(MeadowRootParameter::Draw),
            MeadowPipelines::DrawValueCount,
            flowerValues,
            0);
        const MeadowResources::Instances& flowers = resources_.GetInstances(MeadowInstanceId::Flowers);
        DrawGenerated(commandList, MeadowPipeline::Flower, 12, MeadowInstanceId::Flowers, flowers.count, statistics);
    }

    const MeadowResources::Instances& leaves = resources_.GetInstances(MeadowInstanceId::Leaves);
    DrawGenerated(commandList, MeadowPipeline::Leaf, QuadVertexCount, MeadowInstanceId::Leaves, leaves.count, statistics);
}

void MeadowRenderer::DrawMesh(
    ID3D12GraphicsCommandList* commandList,
    MeadowPipeline pipeline,
    MeadowMeshId meshId,
    RenderStatistics& statistics)
{
    if (!SetPipeline(commandList, pipeline))
    {
        return;
    }

    const MeadowResources::Mesh& mesh = resources_.GetMesh(meshId);
    commandList->SetGraphicsRootShaderResourceView(
        static_cast<UINT>(MeadowRootParameter::Vertices),
        mesh.vertices->GetGPUVirtualAddress());
    commandList->IASetIndexBuffer(&mesh.indexView);
    // Vertex Shader의 SV_VertexID는 Index Buffer에서 읽은 번호입니다.
    commandList->DrawIndexedInstanced(mesh.indexCount, 1, 0, 0, 0);
    statistics.AddDraw(mesh.indexCount / 3);
}

void MeadowRenderer::DrawGrass(
    ID3D12GraphicsCommandList* commandList,
    MeadowInstanceId instanceId,
    const float (&values)[MeadowPipelines::DrawValueCount],
    RenderStatistics& statistics)
{
    if (!SetPipeline(commandList, MeadowPipeline::Grass))
    {
        return;
    }

    const MeadowResources::Instances& instances = resources_.GetInstances(instanceId);
    commandList->SetGraphicsRoot32BitConstants(
        static_cast<UINT>(MeadowRootParameter::Draw),
        MeadowPipelines::DrawValueCount,
        values,
        0);
    commandList->SetGraphicsRootShaderResourceView(
        static_cast<UINT>(MeadowRootParameter::Instances),
        instances.buffer->GetGPUVirtualAddress());
    // 풀잎의 정점 9개를 Index로 다시 써서 Vertex Shader가 정점마다 한 번만 돕니다.
    commandList->IASetIndexBuffer(&resources_.GetBladeIndexView());
    commandList->DrawIndexedInstanced(MeadowResources::BladeIndexCount, instances.count, 0, 0, 0);
    statistics.AddDraw(BladeTriangleCount * instances.count);
}

void MeadowRenderer::DrawGenerated(
    ID3D12GraphicsCommandList* commandList,
    MeadowPipeline pipeline,
    UINT vertexCount,
    MeadowInstanceId instanceId,
    UINT instanceCount,
    RenderStatistics& statistics)
{
    if (instanceCount == 0 || !SetPipeline(commandList, pipeline))
    {
        return;
    }

    if (instanceId != MeadowInstanceId::Count)
    {
        commandList->SetGraphicsRootShaderResourceView(
            static_cast<UINT>(MeadowRootParameter::Instances),
            resources_.GetInstances(instanceId).buffer->GetGPUVirtualAddress());
    }
    commandList->DrawInstanced(vertexCount, instanceCount, 0, 0);
    statistics.AddDraw(vertexCount / 3 * instanceCount);
}

bool MeadowRenderer::SetPipeline(ID3D12GraphicsCommandList* commandList, MeadowPipeline pipeline)
{
    ID3D12PipelineState* const pipelineState =
        pipelines_.Get(pipeline, sampleCount_, renderTargetFormat_);
    if (pipelineState == nullptr)
    {
        return false;
    }
    commandList->SetPipelineState(pipelineState);
    return true;
}

void MeadowRenderer::DrawFluid(ID3D12GraphicsCommandList* commandList, RenderStatistics& statistics)
{
    if (!fluid_.isVisible)
    {
        return;
    }

    if (fluid_.isParticleView)
    {
        if (fluid_.particleCount == 0 || !SetPipeline(commandList, MeadowPipeline::FluidParticles))
        {
            return;
        }
        // 값 : 점의 반지름, 그릴 때 더하는 높이.
        const float values[MeadowPipelines::DrawValueCount] =
        {
            FluidParticleRadius, fluid_.drawHeight, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f
        };
        commandList->SetGraphicsRoot32BitConstants(
            static_cast<UINT>(MeadowRootParameter::Draw),
            MeadowPipelines::DrawValueCount,
            values,
            0);
        commandList->SetGraphicsRootShaderResourceView(
            static_cast<UINT>(MeadowRootParameter::FluidParticles),
            fluid_.particles);
        commandList->DrawInstanced(QuadVertexCount, fluid_.particleCount, 0, 0);
        statistics.AddDraw(2 * fluid_.particleCount);
        return;
    }

    if (fluid_.surfaceColumns < 2 || fluid_.surfaceRows < 2 ||
        !SetPipeline(commandList, MeadowPipeline::FluidSurface))
    {
        return;
    }
    // 값 : 격자의 열 수, 줄 수, 간격, 양 끝을 섞는 너비 / 구간 좌표의 시작(u, v), 그릴 때 더하는 높이, 구간의 u 길이.
    const float values[MeadowPipelines::DrawValueCount] =
    {
        static_cast<float>(fluid_.surfaceColumns),
        static_cast<float>(fluid_.surfaceRows),
        fluid_.surfaceSpacing,
        fluid_.edgeFade,
        fluid_.domainMin.x,
        fluid_.domainMin.y,
        fluid_.drawHeight,
        fluid_.domainSize.x
    };
    commandList->SetGraphicsRoot32BitConstants(
        static_cast<UINT>(MeadowRootParameter::Draw),
        MeadowPipelines::DrawValueCount,
        values,
        0);
    commandList->SetGraphicsRootShaderResourceView(
        static_cast<UINT>(MeadowRootParameter::FluidSurface),
        fluid_.surfacePoints);
    const UINT quadCount = (fluid_.surfaceColumns - 1) * (fluid_.surfaceRows - 1);
    commandList->DrawInstanced(QuadVertexCount * quadCount, 1, 0, 0);
    statistics.AddDraw(2 * quadCount);
}

void MeadowRenderer::WritePass(
    UINT frameIndex,
    Pass pass,
    const MeadowFrameConstants& shared,
    const XMMATRIX& meadowToClip,
    float nearestWaterDistance)
{
    MeadowFrameConstants constants = shared;
    XMStoreFloat4x4(&constants.meadowToClip, XMMatrixTranspose(meadowToClip));
    XMVECTOR determinant;
    XMStoreFloat4x4(
        &constants.clipToMeadow,
        XMMatrixTranspose(XMMatrixInverse(&determinant, meadowToClip)));
    constants.nearestWaterDistance = nearestWaterDistance;
    constants_.Write(frameIndex, static_cast<std::size_t>(pass), &constants);
}
