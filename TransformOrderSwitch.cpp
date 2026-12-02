#include "TransformOrderSwitch.h"

#include "GuideHelpButton.h"
#include "LabValues.h"

#include "imgui.h"

namespace
{
    // TransformOrder와 같은 순서입니다. 정점에 먼저 적용하는 행렬부터 적습니다.
    const char* const OrderNames[] =
    {
        "S * R * T (engine)",
        "T * R * S",
        "R * T * S"
    };
}

void TransformOrderSwitch::Draw(LabRenderState& state, EngineGuideWindow& guideWindow)
{
    int order = static_cast<int>(state.transformOrder);
    ImGui::SetNextItemWidth(150.0f);
    if (ImGui::Combo("Order", &order, OrderNames, IM_ARRAYSIZE(OrderNames)))
    {
        state.transformOrder = static_cast<TransformOrder>(order);
    }
    GuideHelpButton::DrawAtRight(guideWindow, "feature-lab-transform-order");

    // 물체를 감싼 상자는 엔진의 순서로 구하므로, 다른 순서에서는 시야로 고르지 않고 모두 그립니다.
    ImGui::TextDisabled(
        state.transformOrder == TransformOrder::ScaleRotateTranslate
            ? "Move, rotate and scale an object."
            : "Culling is skipped for this order.");
}
