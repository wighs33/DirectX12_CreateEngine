#pragma once

#include "FrameConstantBuffer.h"
#include "MeadowPipelines.h"
#include "MeadowResources.h"
#include "MeadowSpace.h"
#include "MeadowSunCamera.h"
#include "ShadowMap.h"

#include <DirectXMath.h>
#include <d3d12.h>

class Camera;
class D3D12CommandContext;
class RenderStatistics;
class TextureHeap;

// Meadow.hlsl의 MeadowFrameBuffer와 배치가 같은 값입니다. 행렬은 Shader가 읽는 순서로 전치해 담습니다.
struct MeadowFrameConstants
{
    DirectX::XMFLOAT4X4 meadowToClip;
    DirectX::XMFLOAT4X4 clipToMeadow;
    DirectX::XMFLOAT4X4 sunViewProjection;
    DirectX::XMFLOAT4X4 engineShadowMatrix;
    DirectX::XMFLOAT3 cameraPosition;
    float time;
    DirectX::XMFLOAT3 cameraRight;
    float leafScale;
    DirectX::XMFLOAT3 cameraUp;
    float airDensity;
    DirectX::XMFLOAT3 cameraForward;
    float nearestWaterDistance;
    DirectX::XMFLOAT3 sunDirection;
    float waterLevel;
    DirectX::XMFLOAT3 sunColor;
    float halfSize;
    DirectX::XMFLOAT3 skyColor;
    float mapResolution;
    DirectX::XMFLOAT3 airColor;
    float sunShadowTexel;
    DirectX::XMFLOAT3 zenithColor;
    float engineShadowTexel;
    DirectX::XMFLOAT3 horizonColor;
    float engineShadowFilter;
    DirectX::XMFLOAT2 wind;
    DirectX::XMFLOAT2 framePadding;
};

// 이번 Frame에 초원을 그리는 데 필요한 엔진의 값입니다.
struct MeadowFrameInput
{
    const Camera* camera = nullptr;
    // 엔진의 빛이 나아가는 방향입니다. 초원의 해는 그 반대쪽에 뜹니다.
    DirectX::XMFLOAT3 lightDirection{ 0.0f, -1.0f, 0.0f };
    // 엔진 좌표를 엔진의 그림자 맵으로 보내는 행렬과 그 그림자 맵입니다.
    DirectX::XMFLOAT4X4 engineShadowViewProjection{};
    UINT engineShadowSlot = 0;
    UINT engineShadowResolution = 1;
    // 실험실의 그림자 필터입니다. 0은 한 칸과만 견주고 1은 PCF입니다.
    UINT engineShadowFilter = 1;
    // 장면을 그리는 Render Target의 표본 수와 형식입니다. PSO가 같은 값으로 만들어져야 합니다.
    UINT sampleCount = 1;
    DXGI_FORMAT renderTargetFormat = DXGI_FORMAT_UNKNOWN;
    // 끄면 먼 패스 없이 엔진의 깊이 범위로만 그려 Far 평면 너머가 잘립니다.
    bool isDepthSplit = true;
};

// 코드로 그린 초원을 엔진의 배경으로 그립니다.
// 엔진의 Far 평면(100m)보다 먼 산과 하늘은 깊이 범위를 따로 잡아 먼저 그립니다(먼 패스).
// 깊이를 지운 뒤 엔진의 장면을 그리고, 가까운 초원을 엔진과 같은 깊이 범위로 그립니다(가까운 패스).
class MeadowRenderer final
{
public:
    // 초원의 그림자 맵 한 변의 칸 수입니다.
    static constexpr UINT ShadowResolution = 2048;

    MeadowRenderer() = default;
    ~MeadowRenderer() = default;

    MeadowRenderer(const MeadowRenderer&) = delete;
    MeadowRenderer& operator=(const MeadowRenderer&) = delete;

    // 초원을 CPU에서 만들고 GPU에 올립니다. 만든 CPU 데이터는 올린 뒤 버립니다.
    bool Initialize(
        ID3D12Device* device,
        D3D12CommandContext& commandContext,
        TextureHeap& textureHeap);

    // 바람과 물결이 움직이는 시간을 흘려보냅니다.
    void Update(float deltaTime);

    // 세 패스(그림자, 먼, 가까운)의 상수를 씁니다. 엔진의 그림자 카메라를 갱신한 뒤에 부릅니다.
    void BeginFrame(UINT frameIndex, const MeadowFrameInput& input);

    // 해에서 본 깊이를 초원의 그림자 맵에 씁니다. 그릴 대상이 바뀌므로 화면을 연결하기 전에 부릅니다.
    void RenderShadow(
        ID3D12GraphicsCommandList* commandList,
        UINT frameIndex,
        const TextureHeap& textureHeap,
        RenderStatistics& statistics);

    // 엔진의 Far 평면 너머를 그립니다. 다 그린 뒤에 깊이를 지워야 합니다.
    void RenderFar(
        ID3D12GraphicsCommandList* commandList,
        UINT frameIndex,
        const TextureHeap& textureHeap,
        RenderStatistics& statistics);

    // 엔진의 깊이 범위 안을 그립니다. 엔진의 장면을 그린 깊이 위에 그려 캐릭터와 서로 가립니다.
    void RenderNear(
        ID3D12GraphicsCommandList* commandList,
        UINT frameIndex,
        const TextureHeap& textureHeap,
        RenderStatistics& statistics);

    // 초원을 만들고 올리는 데 걸린 시간입니다.
    float GetBuildMilliseconds() const;

private:
    enum class Pass : UINT
    {
        Shadow,
        Far,
        Near,
        Count
    };

    // 패스의 Root Signature와 상수, 지도를 연결합니다. 그림자 패스는 지도를 읽지 않습니다.
    void BindPass(
        ID3D12GraphicsCommandList* commandList,
        UINT frameIndex,
        Pass pass,
        const TextureHeap& textureHeap) const;

    // 땅, 먼 산, 나무, 건물, 깃발, 풀, 꽃, 잎을 그립니다.
    void DrawSolids(
        ID3D12GraphicsCommandList* commandList,
        bool isGrassIncluded,
        RenderStatistics& statistics);
    void DrawMesh(
        ID3D12GraphicsCommandList* commandList,
        MeadowPipeline pipeline,
        MeadowMeshId meshId,
        RenderStatistics& statistics);
    void DrawGrass(
        ID3D12GraphicsCommandList* commandList,
        MeadowInstanceId instanceId,
        const float (&values)[MeadowPipelines::DrawValueCount],
        RenderStatistics& statistics);
    // 정점 Buffer 없이 vertexCount개의 정점을 instanceCount번 그립니다.
    void DrawGenerated(
        ID3D12GraphicsCommandList* commandList,
        MeadowPipeline pipeline,
        UINT vertexCount,
        MeadowInstanceId instanceId,
        UINT instanceCount,
        RenderStatistics& statistics);
    bool SetPipeline(ID3D12GraphicsCommandList* commandList, MeadowPipeline pipeline);

    void WritePass(
        UINT frameIndex,
        Pass pass,
        const MeadowFrameConstants& shared,
        const DirectX::XMMATRIX& meadowToClip,
        float nearestWaterDistance);

    MeadowResources resources_;
    MeadowPipelines pipelines_;
    MeadowSpace space_;
    MeadowSunCamera sunCamera_;
    ShadowMap sunShadowMap_;
    FrameConstantBuffer constants_{ static_cast<UINT>(sizeof(MeadowFrameConstants)) };

    // 깃발이 달린 자리입니다. 깃대 끝에서 6cm 옆입니다.
    DirectX::XMFLOAT3 flagPosition_{};
    float time_ = 0.0f;
    float buildMilliseconds_ = 0.0f;

    // 이번 Frame의 설정입니다. BeginFrame이 채웁니다.
    UINT sampleCount_ = 1;
    DXGI_FORMAT renderTargetFormat_ = DXGI_FORMAT_UNKNOWN;
    UINT engineShadowSlot_ = 0;
    bool isDepthSplit_ = true;
    // 먼 패스의 깊이 범위가 풀이 사라지는 거리보다 가까우면 먼 패스도 풀을 그립니다.
    bool isGrassInFarPass_ = false;
};
