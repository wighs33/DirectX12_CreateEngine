#include "FrustumCullSwitch.h"

#include "Camera.h"
#include "GuideHelpButton.h"
#include "LabValues.h"

#include "imgui.h"

#include <DirectXMath.h>

namespace
{
    // 꼭짓점 번호의 비트가 각각 x(오른쪽), y(위), z(먼 면)입니다. 상자의 모서리는 한 비트만 다른 두 점을 잇습니다.
    constexpr int Edges[12][2] =
    {
        { 0, 1 }, { 2, 3 }, { 0, 2 }, { 1, 3 },
        { 4, 5 }, { 6, 7 }, { 4, 6 }, { 5, 7 },
        { 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 }
    };
}

void FrustumCullSwitch::Draw(
    LabRenderState& state,
    const Camera& camera,
    EngineGuideWindow& guideWindow)
{
    ImGui::Checkbox("Frustum Culling", &state.frustumCulling);
    GuideHelpButton::DrawAtRight(guideWindow, "feature-lab-frustum-cull");

    if (ImGui::Checkbox("Freeze culling view", &state.isCullingFrozen) &&
        state.isCullingFrozen)
    {
        // 누른 순간의 시야를 저장해 두고, 그 뒤로는 카메라를 움직여도 이 시야로 고릅니다.
        DirectX::XMStoreFloat4x4(
            &state.frozenViewProjection,
            DirectX::XMMatrixMultiply(
                camera.GetViewMatrix(),
                camera.GetProjectionMatrix()));
    }
    ImGui::TextDisabled("Freeze, then fly back to see the cut.");
}

void FrustumCullSwitch::DrawFrozenView(
    const LabRenderState& state,
    const Camera& camera,
    const D3D12_VIEWPORT& viewport)
{
    if (!state.isCullingFrozen)
    {
        return;
    }

    // 화면 끝(-1~1)과 깊이 끝(0~1)의 여덟 점을 고정한 행렬의 역행렬로 되돌리면 시야의 꼭짓점이 됩니다.
    const DirectX::XMMATRIX frozen =
        DirectX::XMLoadFloat4x4(&state.frozenViewProjection);
    DirectX::XMVECTOR determinant;
    const DirectX::XMMATRIX inverse = DirectX::XMMatrixInverse(&determinant, frozen);
    const DirectX::XMMATRIX current = DirectX::XMMatrixMultiply(
        camera.GetViewMatrix(),
        camera.GetProjectionMatrix());

    ImVec2 points[8];
    bool isInFront[8] = {};
    for (int corner = 0; corner < 8; ++corner)
    {
        const DirectX::XMVECTOR clipCorner = DirectX::XMVectorSet(
            (corner & 1) != 0 ? 1.0f : -1.0f,
            (corner & 2) != 0 ? 1.0f : -1.0f,
            (corner & 4) != 0 ? 1.0f : 0.0f,
            1.0f);
        const DirectX::XMVECTOR world =
            DirectX::XMVector3TransformCoord(clipCorner, inverse);

        // 지금 카메라로 다시 투영합니다. 카메라 뒤에 있는 점으로는 선을 긋지 않습니다.
        const DirectX::XMVECTOR clip = DirectX::XMVector4Transform(
            DirectX::XMVectorSetW(world, 1.0f),
            current);
        const float w = DirectX::XMVectorGetW(clip);
        isInFront[corner] = w > 0.01f;
        if (!isInFront[corner])
        {
            continue;
        }

        const float x = DirectX::XMVectorGetX(clip) / w;
        const float y = DirectX::XMVectorGetY(clip) / w;
        points[corner] = ImVec2(
            viewport.TopLeftX + (x * 0.5f + 0.5f) * viewport.Width,
            viewport.TopLeftY + (0.5f - y * 0.5f) * viewport.Height);
    }

    // 모든 창의 뒤, 장면의 위에 그립니다.
    ImDrawList* const drawList = ImGui::GetBackgroundDrawList();
    for (const auto& edge : Edges)
    {
        if (isInFront[edge[0]] && isInFront[edge[1]])
        {
            drawList->AddLine(
                points[edge[0]],
                points[edge[1]],
                IM_COL32(255, 196, 64, 255),
                2.0f);
        }
    }
}
