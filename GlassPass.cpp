#include "GlassPass.h"

#include "D3D12RootSignature.h"
#include "LabValues.h"
#include "Mesh.h"
#include "PipelineCache.h"
#include "RenderPassContext.h"
#include "RenderStatistics.h"

#include <algorithm>
#include <array>
#include <cstddef>

namespace
{
    struct GlassPane
    {
        DirectX::XMFLOAT3 center;
        DirectX::XMFLOAT4 color;
    };

    constexpr float PaneSize = 0.8f;

    // 처음 카메라에서 가까운 판부터 적었습니다. 정렬을 끄면 이 순서, 곧 틀린 순서로 그립니다.
    // 실험실 창이 오른쪽을 가리므로 캐릭터 왼쪽에 반씩 겹치게 두고, 가장 먼 판은 캐릭터 뒤로 들어갑니다.
    constexpr std::array<GlassPane, 3> Panes =
    {{
        { DirectX::XMFLOAT3(-0.71f, -0.2f, -0.8f), DirectX::XMFLOAT4(0.90f, 0.18f, 0.15f, 0.45f) },
        { DirectX::XMFLOAT3(-0.57f, -0.2f, -0.1f), DirectX::XMFLOAT4(0.15f, 0.75f, 0.25f, 0.45f) },
        { DirectX::XMFLOAT3(-0.25f, -0.2f, 0.6f), DirectX::XMFLOAT4(0.15f, 0.35f, 0.95f, 0.45f) }
    }};

    float GetDistanceSquared(
        const DirectX::XMFLOAT3& from,
        const DirectX::XMFLOAT3& to)
    {
        const float x = to.x - from.x;
        const float y = to.y - from.y;
        const float z = to.z - from.z;
        return x * x + y * y + z * z;
    }
}

PipelineSettings GlassPass::CreatePipelineSettings(const LabRenderState& lab)
{
    // 판은 앞뒤 어느 쪽에서도 보이도록 면을 지우지 않습니다.
    PipelineSettings settings;
    settings.vertexShader = "VSGlass";
    settings.pixelShader = lab.overdraw ? "PSOverdraw" : "PSGlass";
    settings.cullMode = D3D12_CULL_MODE_NONE;
    settings.sampleCount = lab.sampleCount;
    settings.depthTest = lab.depthTest;
    // 깊이를 남기면 뒤에 그릴 판이 깊이 비교에서 지워져 비쳐 보여야 할 곳이 사라집니다.
    settings.depthWrite = lab.glassDepthWrite;
    settings.blendMode = lab.overdraw ? BlendMode::Additive : BlendMode::AlphaBlend;
    settings.renderTargetFormat = lab.GetSceneTargetFormat();
    return settings;
}

void GlassPass::Draw(
    const RenderPassContext& context,
    const Mesh& planeMesh,
    const DirectX::XMFLOAT3& cameraPosition)
{
    ID3D12GraphicsCommandList* const commandList = context.commandList;
    ID3D12PipelineState* const pipelineState =
        context.pipelines.Get(CreatePipelineSettings(context.lab));
    if (pipelineState == nullptr)
    {
        return;
    }

    std::array<std::size_t, Panes.size()> order{ 0, 1, 2 };
    if (context.lab.sortGlass)
    {
        // 알파 섞기는 이미 칠해진 뒤의 색에 앞의 색을 덮는 계산이므로 먼 것부터 그려야 맞습니다.
        std::sort(
            order.begin(),
            order.end(),
            [&cameraPosition](std::size_t left, std::size_t right)
            {
                return GetDistanceSquared(cameraPosition, Panes[left].center) >
                    GetDistanceSquared(cameraPosition, Panes[right].center);
            });
    }

    commandList->SetPipelineState(pipelineState);
    planeMesh.Bind(commandList);
    for (const std::size_t paneIndex : order)
    {
        // Shader의 labDraw0 = (가운데 xyz, 한 변), labDraw1 = 색과 알파
        const GlassPane& pane = Panes[paneIndex];
        const float values[D3D12RootSignature::LabDrawValueCount] =
        {
            pane.center.x,
            pane.center.y,
            pane.center.z,
            PaneSize,
            pane.color.x,
            pane.color.y,
            pane.color.z,
            pane.color.w
        };
        commandList->SetGraphicsRoot32BitConstants(
            static_cast<UINT>(RootParameter::LabDraw),
            D3D12RootSignature::LabDrawValueCount,
            values,
            0);
        planeMesh.DrawInstances(commandList, 1);
        context.statistics.AddDraw(planeMesh.GetTriangleCount());
    }
}
