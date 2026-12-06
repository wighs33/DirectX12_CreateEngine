#pragma once

#include "CubeFieldPass.h"
#include "D3D12RootSignature.h"
#include "LabValues.h"
#include "PipelineCache.h"
#include "SceneConstants.h"
#include "SceneVisibility.h"
#include "ShadowCamera.h"
#include "ShadowMap.h"

#include <DirectXMath.h>
#include <d3d12.h>

#include <array>
#include <vector>

class Camera;
class D3D12CommandContext;
class RenderStatistics;
class ResourceManager;
class Scene;
class TextureHeap;
struct RenderPassContext;

// 보이는 물체를 고르고 값을 쓴 뒤 패스를 정해진 순서로 그립니다.
class SceneRenderer final
{
public:
    SceneRenderer() = default;
    ~SceneRenderer() = default;

    SceneRenderer(const SceneRenderer&) = delete;
    SceneRenderer& operator=(const SceneRenderer&) = delete;

    // Root Signature와 그림자 맵을 만듭니다. 패스의 PSO는 처음 쓸 때 만듭니다.
    bool Initialize(ID3D12Device* device, TextureHeap& textureHeap);

    // 명령을 기록하기 전에 이번 Frame의 물체와 재질 수만큼 상수 버퍼의 칸을 확보합니다.
    bool Prepare(
        ID3D12Device* device,
        D3D12CommandContext& commandContext,
        const Scene& scene,
        const ResourceManager& resourceManager);

    // 이번 Frame에 그릴 물체를 고르고 값을 쓴 뒤 모든 패스가 함께 쓰는 것을 연결합니다.
    void BeginFrame(
        ID3D12GraphicsCommandList* commandList,
        UINT frameIndex,
        const Scene& scene,
        const Camera& camera,
        const ResourceManager& resourceManager,
        const LabRenderState& lab,
        const LabShaderValues& labShader,
        RenderStatistics& statistics);

    // 그릴 대상을 그림자 맵으로 바꾸므로 화면을 연결하기 전에 부릅니다.
    void RenderShadow(
        ID3D12GraphicsCommandList* commandList,
        UINT frameIndex,
        const ResourceManager& resourceManager,
        const LabRenderState& lab,
        RenderStatistics& statistics);

    // 이미 연결된 Render Target에 장면을 그립니다.
    void RenderScene(
        ID3D12GraphicsCommandList* commandList,
        UINT frameIndex,
        const ResourceManager& resourceManager,
        const LabRenderState& lab,
        RenderStatistics& statistics);

    // 실험실이 장면과 따로 그리는 큐브 밭과 유리판입니다. 반투명한 유리판을 위해 장면을 다 그린 뒤 부릅니다.
    void RenderLabObjects(
        ID3D12GraphicsCommandList* commandList,
        UINT frameIndex,
        const ResourceManager& resourceManager,
        const LabRenderState& lab,
        const Camera& camera,
        RenderStatistics& statistics);

    // 그림자 맵을 새 크기로 다시 만듭니다. GPU가 이전 그림자 맵을 다 쓴 뒤에만 부릅니다.
    bool ResizeShadowMap(
        ID3D12Device* device,
        TextureHeap& textureHeap,
        UINT resolution);
    const ShadowMap& GetShadowMap() const;
    // 이번 Frame에 그림자 맵을 그린 빛의 시점입니다. BeginFrame 뒤에 읽습니다.
    const ShadowCamera& GetShadowCamera() const;

    // Root Signature와 Heap, Frame 상수를 다시 연결합니다.
    // 자기 Root Signature를 쓰는 패스(초원)가 끝난 뒤 엔진의 패스를 이어 그릴 때 부릅니다.
    void BindCommonState(
        ID3D12GraphicsCommandList* commandList,
        UINT frameIndex,
        const ResourceManager& resourceManager) const;

    PipelineCache& GetPipelines();

    // 실험실 스위치로 만들 수 있는 PSO를 모두 미리 만들고 걸린 시간을 돌려줍니다.
    float PrebuildPipelines(const std::vector<UINT>& sampleCounts);

    // 실험실 창에 보여 줄 PSO 수와 큐브 밭의 기록 시간을 적습니다.
    void ReadLabValues(LabReadings& readings) const;

private:
    // 실험실 설정 하나로 모든 패스의 PSO 설정을 만듭니다.
    static std::array<PipelineSettings, 5> CreateAllPipelineSettings(const LabRenderState& lab);

    RenderPassContext CreatePassContext(
        ID3D12GraphicsCommandList* commandList,
        UINT frameIndex,
        const std::vector<VisibleObject>& visibleObjects,
        const ResourceManager& resourceManager,
        const LabRenderState& lab,
        RenderStatistics& statistics);

    // 고른 물체와 그 재질의 값을 상수 버퍼에 씁니다.
    void WriteConstants(
        UINT frameIndex,
        const Scene& scene,
        const Camera& camera,
        const DirectX::XMMATRIX& viewProjectionMatrix,
        const LabRenderState& lab,
        const LabShaderValues& labShader);

    D3D12RootSignature rootSignature_;
    PipelineCache pipelines_;
    SceneVisibility visibility_;
    SceneConstants constants_;

    ShadowCamera shadowCamera_;
    ShadowMap shadowMap_;
    CubeFieldPass cubeFieldPass_;
    bool hasDrawnCubeField_ = false;
};
