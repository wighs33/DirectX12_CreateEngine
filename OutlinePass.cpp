#include "OutlinePass.h"

#include "GameObject.h"
#include "LabValues.h"
#include "Model.h"
#include "PipelineCache.h"
#include "RenderPassContext.h"
#include "RenderStatistics.h"
#include "SceneConstants.h"

#include <memory>

PipelineSettings OutlinePass::CreatePipelineSettings(const LabRenderState& lab)
{
    // 앞면을 제거하고 남은 뒷면을 VSOutline이 바깥쪽으로 밀어냅니다.
    // 실험실에서 앞면 제거를 끄면 부풀린 앞면이 물체를 덮어 외곽선 색 덩어리가 됩니다.
    PipelineSettings settings;
    settings.vertexShader = "VSOutline";
    settings.pixelShader = lab.overdraw ? "PSOverdraw" : "PSOutline";
    settings.cullMode = lab.outlineFrontCull
        ? D3D12_CULL_MODE_FRONT
        : D3D12_CULL_MODE_NONE;
    settings.sampleCount = lab.sampleCount;
    settings.depthTest = lab.depthTest;
    settings.blendMode = lab.overdraw ? BlendMode::Additive : BlendMode::Opaque;
    settings.renderTargetFormat = lab.GetSceneTargetFormat();
    return settings;
}

void OutlinePass::Draw(const RenderPassContext& context)
{
    ID3D12GraphicsCommandList* const commandList = context.commandList;
    ID3D12PipelineState* const pipelineState =
        context.pipelines.Get(CreatePipelineSettings(context.lab));
    if (pipelineState == nullptr)
    {
        return;
    }

    // [12~16단계] 외곽선 PSO로 바꿔 같은 조각을 한 번 더 그립니다.
    commandList->SetPipelineState(pipelineState);

    for (const VisibleObject& object : context.visibleObjects)
    {
        context.constants.BindObject(
            commandList,
            context.frameIndex,
            object.objectIndex);

        const Model& model = *object.gameObject->GetModel();
        for (const std::unique_ptr<ModelPart>& part : model.GetParts())
        {
            const Material& material =
                model.GetMaterials()[part->materialIndex];
            if (!material.HasOutline())
            {
                continue;
            }

            context.constants.BindMaterial(
                commandList,
                context.frameIndex,
                material);
            part->mesh.Draw(commandList);
            context.statistics.AddDraw(part->mesh.GetTriangleCount());
        }
    }
}
