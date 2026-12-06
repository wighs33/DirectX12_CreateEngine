#include "SceneRenderer.h"

#include "Camera.h"
#include "GameObject.h"
#include "GlassPass.h"
#include "Model.h"
#include "OutlinePass.h"
#include "RenderPassContext.h"
#include "RenderStatistics.h"
#include "ResourceManager.h"
#include "Scene.h"
#include "ShadowPass.h"
#include "TextureHeap.h"
#include "ToonPass.h"

#include <chrono>
#include <memory>

namespace
{
    // 모델의 첫 조각입니다. 실험실은 기본 도형의 Mesh를 빌려 그립니다.
    const Mesh* FindFirstMesh(
        const ResourceManager& resourceManager,
        const char* modelId)
    {
        const Model* const model = resourceManager.FindModel(modelId);
        if (model == nullptr || model->GetParts().empty())
        {
            return nullptr;
        }
        return &model->GetParts().front()->mesh;
    }
}

bool SceneRenderer::Initialize(ID3D12Device* device, TextureHeap& textureHeap)
{
    if (!rootSignature_.Initialize(device))
    {
        return false;
    }

    pipelines_.Initialize(device, rootSignature_);
    return shadowMap_.Initialize(device, textureHeap, ShadowSettings::Resolution);
}

bool SceneRenderer::Prepare(
    ID3D12Device* device,
    D3D12CommandContext& commandContext,
    const Scene& scene,
    const ResourceManager& resourceManager)
{
    return constants_.EnsureCapacity(
        device,
        commandContext,
        scene.GetGameObjectCount(),
        resourceManager.GetMaterialCount());
}

void SceneRenderer::BeginFrame(
    ID3D12GraphicsCommandList* commandList,
    UINT frameIndex,
    const Scene& scene,
    const Camera& camera,
    const ResourceManager& resourceManager,
    const LabRenderState& lab,
    const LabShaderValues& labShader,
    RenderStatistics& statistics)
{
    const DirectX::XMMATRIX viewProjectionMatrix = DirectX::XMMatrixMultiply(
        camera.GetViewMatrix(),
        camera.GetProjectionMatrix());

    shadowCamera_.Update(scene, camera, shadowMap_.GetResolution());

    // 실험실에서 고정하면 그때의 카메라 시야로 계속 고르므로, 카메라를 옮겨 시야 밖에서 빠지는 물체를 볼 수 있습니다.
    const DirectX::XMMATRIX cullingMatrix = lab.isCullingFrozen
        ? DirectX::XMLoadFloat4x4(&lab.frozenViewProjection)
        : viewProjectionMatrix;
    // 곱하는 순서를 바꾸면 물체를 감싸는 상자와 실제로 그려지는 자리가 달라지므로 시야로 고르지 않습니다.
    const bool isCullingEnabled =
        lab.frustumCulling &&
        lab.transformOrder == TransformOrder::ScaleRotateTranslate;
    visibility_.Collect(
        scene,
        cullingMatrix,
        shadowCamera_.GetViewProjectionMatrix(),
        isCullingEnabled);
    statistics.SetVisibility(
        visibility_.GetCameraObjects().size(),
        visibility_.GetCulledObjectCount());

    WriteConstants(frameIndex, scene, camera, viewProjectionMatrix, lab, labShader);
    BindCommonState(commandList, frameIndex, resourceManager);
}

void SceneRenderer::RenderShadow(
    ID3D12GraphicsCommandList* commandList,
    UINT frameIndex,
    const ResourceManager& resourceManager,
    const LabRenderState& lab,
    RenderStatistics& statistics)
{
    // 화면 밖의 물체도 그림자를 드리우므로 빛의 시야에 들어온 물체를 그립니다.
    ShadowPass::Draw(CreatePassContext(
        commandList,
        frameIndex,
        visibility_.GetLightObjects(),
        resourceManager,
        lab,
        statistics));
}

void SceneRenderer::RenderScene(
    ID3D12GraphicsCommandList* commandList,
    UINT frameIndex,
    const ResourceManager& resourceManager,
    const LabRenderState& lab,
    RenderStatistics& statistics)
{
    const RenderPassContext context = CreatePassContext(
        commandList,
        frameIndex,
        visibility_.GetCameraObjects(),
        resourceManager,
        lab,
        statistics);

    // 물체를 먼저 그려 두면 안쪽에 가려진 외곽선은 깊이 비교에서 지워집니다.
    ToonPass::Draw(context);
    OutlinePass::Draw(context);
}

void SceneRenderer::RenderLabObjects(
    ID3D12GraphicsCommandList* commandList,
    UINT frameIndex,
    const ResourceManager& resourceManager,
    const LabRenderState& lab,
    const Camera& camera,
    RenderStatistics& statistics)
{
    hasDrawnCubeField_ = false;
    if (!lab.showCubeField && !lab.showGlass)
    {
        return;
    }

    const RenderPassContext context = CreatePassContext(
        commandList,
        frameIndex,
        visibility_.GetCameraObjects(),
        resourceManager,
        lab,
        statistics);

    const Mesh* const cubeMesh = FindFirstMesh(resourceManager, "Cube");
    if (lab.showCubeField && cubeMesh != nullptr)
    {
        cubeFieldPass_.Draw(context, *cubeMesh);
        hasDrawnCubeField_ = true;
    }

    // 반투명한 판은 불투명한 것이 모두 칠해진 뒤에 그려야 뒤의 색과 섞을 수 있습니다.
    const Mesh* const planeMesh = FindFirstMesh(resourceManager, "Plane");
    if (lab.showGlass && planeMesh != nullptr)
    {
        GlassPass::Draw(context, *planeMesh, camera.GetPosition());
    }
}

bool SceneRenderer::ResizeShadowMap(
    ID3D12Device* device,
    TextureHeap& textureHeap,
    UINT resolution)
{
    return shadowMap_.Initialize(device, textureHeap, resolution);
}

const ShadowMap& SceneRenderer::GetShadowMap() const
{
    return shadowMap_;
}

const ShadowCamera& SceneRenderer::GetShadowCamera() const
{
    return shadowCamera_;
}

PipelineCache& SceneRenderer::GetPipelines()
{
    return pipelines_;
}

float SceneRenderer::PrebuildPipelines(const std::vector<UINT>& sampleCounts)
{
    const auto start = std::chrono::steady_clock::now();

    // 켜고 끄는 값 여섯 개의 조합을 0~63의 비트로 셉니다.
    // 표본 수와 컬링까지 곱하면 조합이 금세 수백 개가 됩니다. 같은 설정은 캐시가 한 번만 만듭니다.
    constexpr UINT FlagCount = 6;
    const D3D12_CULL_MODE cullModes[] =
    {
        D3D12_CULL_MODE_BACK,
        D3D12_CULL_MODE_FRONT,
        D3D12_CULL_MODE_NONE
    };
    for (const UINT sampleCount : sampleCounts)
    {
        for (const D3D12_CULL_MODE cullMode : cullModes)
        {
            for (UINT flags = 0; flags < (1u << FlagCount); ++flags)
            {
                LabRenderState lab;
                lab.sampleCount = sampleCount;
                lab.toonCullMode = cullMode;
                lab.depthTest = (flags & 1u) != 0;
                lab.overdraw = (flags & 2u) != 0;
                lab.srgbTarget = (flags & 4u) != 0;
                lab.outlineFrontCull = (flags & 8u) != 0;
                lab.glassDepthWrite = (flags & 16u) != 0;
                lab.slopeScaledShadowBias = (flags & 32u) != 0;
                for (const PipelineSettings& settings : CreateAllPipelineSettings(lab))
                {
                    pipelines_.Get(settings);
                }
            }
        }
    }

    const auto end = std::chrono::steady_clock::now();
    return std::chrono::duration<float, std::milli>(end - start).count();
}

void SceneRenderer::ReadLabValues(LabReadings& readings) const
{
    readings.pipelineCount = pipelines_.GetCount();
    readings.lastPipelineMilliseconds = pipelines_.GetLastBuildMilliseconds();
    readings.fieldDrawCalls = hasDrawnCubeField_ ? cubeFieldPass_.GetDrawCallCount() : 0;
    readings.fieldRecordMilliseconds =
        hasDrawnCubeField_ ? cubeFieldPass_.GetRecordMilliseconds() : 0.0f;
}

std::array<PipelineSettings, 5> SceneRenderer::CreateAllPipelineSettings(
    const LabRenderState& lab)
{
    return
    {
        ShadowPass::CreatePipelineSettings(lab),
        ToonPass::CreatePipelineSettings(lab),
        OutlinePass::CreatePipelineSettings(lab),
        CubeFieldPass::CreatePipelineSettings(lab),
        GlassPass::CreatePipelineSettings(lab)
    };
}

RenderPassContext SceneRenderer::CreatePassContext(
    ID3D12GraphicsCommandList* commandList,
    UINT frameIndex,
    const std::vector<VisibleObject>& visibleObjects,
    const ResourceManager& resourceManager,
    const LabRenderState& lab,
    RenderStatistics& statistics)
{
    return
    {
        commandList,
        frameIndex,
        visibleObjects,
        constants_,
        resourceManager.GetTextureHeap(),
        shadowMap_,
        statistics,
        pipelines_,
        lab
    };
}

void SceneRenderer::WriteConstants(
    UINT frameIndex,
    const Scene& scene,
    const Camera& camera,
    const DirectX::XMMATRIX& viewProjectionMatrix,
    const LabRenderState& lab,
    const LabShaderValues& labShader)
{
    constants_.WriteFrame(
        frameIndex,
        scene.GetLighting(),
        camera,
        shadowCamera_,
        viewProjectionMatrix,
        shadowMap_.GetResolution(),
        labShader,
        lab.srgbTarget);

    for (const VisibleObject& object : visibility_.GetAllObjects())
    {
        constants_.WriteObject(
            frameIndex,
            object.objectIndex,
            object.gameObject->GetTransform().GetWorldMatrix(lab.transformOrder),
            viewProjectionMatrix);
    }

    // 그림자 패스는 재질을 쓰지 않으므로 재질은 화면에 보이는 물체만 씁니다.
    for (const VisibleObject& object : visibility_.GetCameraObjects())
    {
        for (const Material& material :
             object.gameObject->GetModel()->GetMaterials())
        {
            constants_.WriteMaterial(frameIndex, material);
        }
    }
}

void SceneRenderer::BindCommonState(
    ID3D12GraphicsCommandList* commandList,
    UINT frameIndex,
    const ResourceManager& resourceManager) const
{
    // [5단계] b0~b3 값과 t0~t1 Texture를 사용할 Root Signature를 연결합니다.
    commandList->SetGraphicsRootSignature(rootSignature_.Get());

    // 모든 Texture의 SRV가 들어 있는 Heap을 연결하고 어느 칸을 쓸지는 조각마다 정합니다.
    ID3D12DescriptorHeap* const descriptorHeaps[] =
    {
        resourceManager.GetTextureHeap().GetHeap()
    };
    commandList->SetDescriptorHeaps(_countof(descriptorHeaps), descriptorHeaps);
    constants_.BindFrame(commandList, frameIndex);

    // [6단계] Input Assembler가 Vertex를 세 개씩 묶는 Triangle List를 사용하도록 설정합니다.
    commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
}
