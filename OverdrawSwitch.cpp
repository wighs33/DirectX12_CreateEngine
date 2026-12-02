#include "OverdrawSwitch.h"

#include "GuideHelpButton.h"
#include "LabValues.h"

#include "imgui.h"

void OverdrawSwitch::Draw(LabRenderState& state, EngineGuideWindow& guideWindow)
{
    // 켜면 모든 패스가 PSOverdraw와 더하기 Blend로 바뀌고 화면은 검은색에서 시작합니다.
    ImGui::Checkbox("Overdraw view", &state.overdraw);
    GuideHelpButton::DrawAtRight(guideWindow, "feature-lab-overdraw");

    // 큐브 밭은 처음 카메라에서 가까운 줄부터 그립니다. 거꾸로 하면 뒤의 큐브부터 칠합니다.
    ImGui::Checkbox("Cube field back to front", &state.reverseFieldOrder);
    ImGui::TextDisabled("Turn on the cube field to compare.");
}
