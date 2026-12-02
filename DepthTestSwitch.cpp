#include "DepthTestSwitch.h"

#include "GuideHelpButton.h"
#include "LabValues.h"

#include "imgui.h"

void DepthTestSwitch::Draw(LabRenderState& state, EngineGuideWindow& guideWindow)
{
    // PSO의 DepthEnable이 달라지므로 패스는 다른 PSO를 꺼내 씁니다.
    ImGui::Checkbox("Depth Test", &state.depthTest);
    GuideHelpButton::DrawAtRight(guideWindow, "feature-lab-depth-test");
    ImGui::TextDisabled("Off: whatever is drawn last wins.");
}
