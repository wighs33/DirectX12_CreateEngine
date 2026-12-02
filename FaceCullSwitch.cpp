#include "FaceCullSwitch.h"

#include "GuideHelpButton.h"
#include "LabValues.h"

#include "imgui.h"

namespace
{
    // D3D12_CULL_MODE는 NONE(1), FRONT(2), BACK(3) 순서입니다.
    const char* const CullModeNames[] = { "None", "Front", "Back" };
}

void FaceCullSwitch::Draw(LabRenderState& state, EngineGuideWindow& guideWindow)
{
    int cullIndex =
        static_cast<int>(state.toonCullMode) - static_cast<int>(D3D12_CULL_MODE_NONE);
    ImGui::SetNextItemWidth(110.0f);
    if (ImGui::Combo(
            "Object Cull",
            &cullIndex,
            CullModeNames,
            IM_ARRAYSIZE(CullModeNames)))
    {
        state.toonCullMode = static_cast<D3D12_CULL_MODE>(
            cullIndex + static_cast<int>(D3D12_CULL_MODE_NONE));
    }
    GuideHelpButton::DrawAtRight(guideWindow, "feature-lab-face-cull");

    // 끄면 부풀린 앞면이 물체를 덮어 외곽선 색 덩어리가 됩니다.
    ImGui::Checkbox("Outline culls front faces", &state.outlineFrontCull);
    ImGui::TextDisabled("Front cull shows the inside of objects.");
}
