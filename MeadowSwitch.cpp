#include "MeadowSwitch.h"

#include "GuideHelpButton.h"
#include "LabValues.h"

#include "imgui.h"

void MeadowSwitch::Draw(
    LabRenderState& state,
    const LabReadings& readings,
    EngineGuideWindow& guideWindow)
{
    // 끄면 장면 뒤에 지우는 색만 남습니다.
    ImGui::Checkbox("Meadow background", &state.showMeadow);
    GuideHelpButton::DrawAtRight(guideWindow, "feature-lab-meadow");

    // 끄면 먼 패스 없이 엔진의 Near, Far 평면 안만 그립니다.
    ImGui::BeginDisabled(!state.showMeadow);
    ImGui::Checkbox("Split depth range", &state.meadowDepthSplit);
    GuideHelpButton::DrawAtRight(guideWindow, "feature-lab-depth-split");
    ImGui::EndDisabled();

    ImGui::TextDisabled("Built on the CPU in %.0f ms at startup.", readings.meadowBuildMilliseconds);
}
