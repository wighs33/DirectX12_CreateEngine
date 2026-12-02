#include "CubeFieldPass.h"

#include "D3D12RootSignature.h"
#include "LabValues.h"
#include "Mesh.h"
#include "PipelineCache.h"
#include "RenderPassContext.h"
#include "RenderStatistics.h"
#include "ShadowMap.h"
#include "TextureHeap.h"

#include <chrono>

namespace
{
    // 큐브 수와 상관없이 밭의 넓이는 같고, 큐브는 칸의 절반 크기입니다.
    constexpr float FieldWidth = 19.2f;
    constexpr float CubeSizeInCell = 0.5f;
    // 카메라가 처음 보는 방향으로 장면의 물체보다 뒤쪽, 카메라보다 1m 낮은 높이에 둡니다.
    constexpr float FieldCenterX = 0.0f;
    constexpr float FieldBaseY = -1.0f;
    constexpr float FieldCenterZ = 12.0f;
}

PipelineSettings CubeFieldPass::CreatePipelineSettings(const LabRenderState& lab)
{
    PipelineSettings settings;
    settings.vertexShader = "VSField";
    settings.pixelShader = lab.overdraw ? "PSOverdraw" : "PSField";
    settings.cullMode = lab.toonCullMode;
    settings.sampleCount = lab.sampleCount;
    settings.depthTest = lab.depthTest;
    settings.blendMode = lab.overdraw ? BlendMode::Additive : BlendMode::Opaque;
    settings.renderTargetFormat = lab.GetSceneTargetFormat();
    return settings;
}

void CubeFieldPass::Draw(const RenderPassContext& context, const Mesh& cubeMesh)
{
    const LabRenderState& lab = context.lab;
    ID3D12GraphicsCommandList* const commandList = context.commandList;
    ID3D12PipelineState* const pipelineState =
        context.pipelines.Get(CreatePipelineSettings(lab));
    if (pipelineState == nullptr || lab.cubeFieldSide == 0)
    {
        drawCallCount_ = 0;
        return;
    }

    // 명령을 기록하는 CPU 시간만 잽니다. GPU가 그리는 시간은 GpuTimer가 잽니다.
    const auto start = std::chrono::steady_clock::now();

    commandList->SetPipelineState(pipelineState);
    commandList->SetGraphicsRootDescriptorTable(
        static_cast<UINT>(RootParameter::ShadowMap),
        context.textureHeap.GetGpuHandle(context.shadowMap.GetDescriptorSlot()));
    cubeMesh.Bind(commandList);

    // Shader의 labDraw0 = (한 변의 개수, 첫 번호, 간격, 크기), labDraw1 = (가운데 xyz, 거꾸로 그리기)
    const UINT side = lab.cubeFieldSide;
    const UINT cubeCount = side * side;
    const float spacing = FieldWidth / static_cast<float>(side);
    const float cubeSize = spacing * CubeSizeInCell;
    const float values[D3D12RootSignature::LabDrawValueCount] =
    {
        static_cast<float>(side),
        0.0f,
        spacing,
        cubeSize,
        FieldCenterX,
        FieldBaseY + cubeSize * 0.5f,
        FieldCenterZ,
        lab.reverseFieldOrder ? 1.0f : 0.0f
    };
    commandList->SetGraphicsRoot32BitConstants(
        static_cast<UINT>(RootParameter::LabDraw),
        D3D12RootSignature::LabDrawValueCount,
        values,
        0);

    if (lab.instancing)
    {
        // 큐브가 몇 개든 그리기 명령은 하나입니다. Vertex Shader가 SV_InstanceID로 자기 자리를 찾습니다.
        cubeMesh.DrawInstances(commandList, cubeCount);
        context.statistics.AddDraw(cubeMesh.GetTriangleCount() * cubeCount);
        drawCallCount_ = 1;
    }
    else
    {
        // 큐브마다 첫 번호 하나만 바꿔 따로 그립니다. 명령 수만큼 CPU가 기록하고 GPU가 하나씩 받습니다.
        for (UINT index = 0; index < cubeCount; ++index)
        {
            const float firstIndex = static_cast<float>(index);
            commandList->SetGraphicsRoot32BitConstants(
                static_cast<UINT>(RootParameter::LabDraw),
                1,
                &firstIndex,
                1);
            cubeMesh.DrawInstances(commandList, 1);
            context.statistics.AddDraw(cubeMesh.GetTriangleCount());
        }
        drawCallCount_ = cubeCount;
    }

    const auto end = std::chrono::steady_clock::now();
    recordMilliseconds_ =
        std::chrono::duration<float, std::milli>(end - start).count();
}

float CubeFieldPass::GetRecordMilliseconds() const
{
    return recordMilliseconds_;
}

std::uint32_t CubeFieldPass::GetDrawCallCount() const
{
    return drawCallCount_;
}
