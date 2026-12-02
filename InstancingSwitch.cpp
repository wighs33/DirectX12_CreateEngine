#include "InstancingSwitch.h"

#include "GuideHelpButton.h"
#include "LabValues.h"

#include "imgui.h"

void InstancingSwitch::Draw(
    LabRenderState& state,
    const LabReadings& readings,
    EngineGuideWindow& guideWindow)
{
    ImGui::Checkbox("Cube field", &state.showCubeField);
    GuideHelpButton::DrawAtRight(guideWindow, "feature-lab-instancing");

    // 한 변의 개수이며 큐브는 그 제곱만큼 놓입니다.
    int side = static_cast<int>(state.cubeFieldSide);
    ImGui::SetNextItemWidth(150.0f);
    if (ImGui::SliderInt("Side", &side, 8, 128))
    {
        state.cubeFieldSide = static_cast<UINT>(side);
    }
    ImGui::Checkbox("Instancing (one draw)", &state.instancing);

    ImGui::Text(
        "%u cubes, %u draws, CPU %.2f ms",
        state.cubeFieldSide * state.cubeFieldSide,
        readings.fieldDrawCalls,
        readings.fieldRecordMilliseconds);
}
