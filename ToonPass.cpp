#include "ToonPass.h"

#include "D3D12RootSignature.h"
#include "GameObject.h"
#include "LabValues.h"
#include "Model.h"
#include "PipelineCache.h"
#include "RenderPassContext.h"
#include "RenderStatistics.h"
#include "SceneConstants.h"
#include "ShadowMap.h"
#include "Texture.h"
#include "TextureHeap.h"

#include <memory>

PipelineSettings ToonPass::CreatePipelineSettings(const LabRenderState& lab)
{
    PipelineSettings settings;
    settings.vertexShader = "VSMain";
    // Overdraw 보기에서는 명암 대신 칠한 횟수만큼 밝기를 더합니다.
    settings.pixelShader = lab.overdraw ? "PSOverdraw" : "PSMain";
    settings.cullMode = lab.toonCullMode;
    settings.sampleCount = lab.sampleCount;
    settings.depthTest = lab.depthTest;
    settings.blendMode = lab.overdraw ? BlendMode::Additive : BlendMode::Opaque;
    settings.renderTargetFormat = lab.GetSceneTargetFormat();
    return settings;
}

void ToonPass::Draw(const RenderPassContext& context)
{
    ID3D12GraphicsCommandList* const commandList = context.commandList;
    ID3D12PipelineState* const pipelineState =
        context.pipelines.Get(CreatePipelineSettings(context.lab));
    if (pipelineState == nullptr)
    {
        return;
    }

    // [12단계] 두 단 명암을 그리는 Graphics Pipeline State를 연결합니다.
    commandList->SetPipelineState(pipelineState);

    // t1 Table이 조금 전에 그린 그림자 맵을 가리키게 합니다.
    commandList->SetGraphicsRootDescriptorTable(
        static_cast<UINT>(RootParameter::ShadowMap),
        context.textureHeap.GetGpuHandle(
            context.shadowMap.GetDescriptorSlot()));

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
            context.constants.BindMaterial(
                commandList,
                context.frameIndex,
                material);

            // t0 Table이 재질의 Texture 칸을 가리키게 합니다.
            // 실험실에서 sRGB 읽기를 끄면 같은 Texture를 값 그대로 읽는 옆 칸을 씁니다.
            commandList->SetGraphicsRootDescriptorTable(
                static_cast<UINT>(RootParameter::Texture),
                context.textureHeap.GetGpuHandle(
                    material.GetTexture().GetDescriptorSlot(context.lab.srgbTexture)));

            part->mesh.Draw(commandList);
            context.statistics.AddDraw(part->mesh.GetTriangleCount());
        }
    }
}
