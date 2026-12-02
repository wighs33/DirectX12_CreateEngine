#include "SrgbSwitch.h"

#include "GuideHelpButton.h"
#include "LabValues.h"

#include "imgui.h"

void SrgbSwitch::Draw(LabRenderState& state, EngineGuideWindow& guideWindow)
{
    // 끄면 같은 Texture를 값 그대로 읽는 SRV 칸을 씁니다.
    ImGui::Checkbox("sRGB texture read", &state.srgbTexture);
    GuideHelpButton::DrawAtRight(guideWindow, "feature-lab-srgb");

    // 끄면 같은 색 Buffer를 값 그대로 저장하는 RTV와 그 형식의 PSO를 씁니다.
    ImGui::Checkbox("sRGB target write", &state.srgbTarget);
    ImGui::TextDisabled("Lighting math needs linear color.");
}
