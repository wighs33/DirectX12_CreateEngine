#include "OutlineNormalSwitch.h"

#include "GuideHelpButton.h"
#include "LabValues.h"

#include "imgui.h"

void OutlineNormalSwitch::Draw(LabShaderValues& values, EngineGuideWindow& guideWindow)
{
    // Shader의 outlineNormalSource : 0은 베이크한 방향, 1은 정점의 노멀입니다.
    int source = static_cast<int>(values.outlineNormalSource);
    ImGui::RadioButton("Baked normal", &source, 0);
    ImGui::SameLine();
    ImGui::RadioButton("Vertex normal", &source, 1);
    values.outlineNormalSource = static_cast<UINT>(source);
    GuideHelpButton::DrawAtRight(guideWindow, "feature-lab-outline-normal");
    ImGui::TextDisabled("Look at the corners of a cube.");
}
