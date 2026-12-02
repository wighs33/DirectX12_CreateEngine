#include "ShadowPass.h"

#include "GameObject.h"
#include "LabValues.h"
#include "Model.h"
#include "PipelineCache.h"
#include "RenderPassContext.h"
#include "RenderStatistics.h"
#include "SceneConstants.h"
#include "ShadowMap.h"
#include "ShadowSettings.h"

#include <memory>

PipelineSettings ShadowPass::CreatePipelineSettings(const LabRenderState& lab)
{
    // 색을 쓰지 않으므로 Pixel Shader가 없고 깊이만 남습니다.
    // 그림자 맵에는 표본이 하나이고 깊이 비교도 늘 켭니다.
    PipelineSettings settings;
    settings.vertexShader = "VSShadow";
    settings.pixelShader = nullptr;
    settings.cullMode = D3D12_CULL_MODE_BACK;
    settings.slopeScaledDepthBias = lab.slopeScaledShadowBias
        ? ShadowSettings::SlopeScaledDepthBias
        : 0.0f;
    return settings;
}

void ShadowPass::Draw(const RenderPassContext& context)
{
    ID3D12GraphicsCommandList* const commandList = context.commandList;
    ID3D12PipelineState* const pipelineState =
        context.pipelines.Get(CreatePipelineSettings(context.lab));

    // [7~11단계] 화면 대신 그림자 맵을 그릴 대상으로 연결하고 지웁니다.
    context.shadowMap.BeginWrite(commandList);

    // [12~16단계] 깊이만 쓰는 PSO로 빛에 보이는 조각을 모두 그립니다. 재질과 Texture는 필요 없습니다.
    if (pipelineState != nullptr)
    {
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
                part->mesh.Draw(commandList);
                context.statistics.AddDraw(part->mesh.GetTriangleCount());
            }
        }
    }

    // 다음 패스가 Texture로 읽을 수 있게 합니다.
    context.shadowMap.EndWrite(commandList);
}
