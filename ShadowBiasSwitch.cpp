#include "ShadowBiasSwitch.h"

#include "GuideHelpButton.h"
#include "LabValues.h"

#include "imgui.h"

void ShadowBiasSwitch::Draw(
    LabRenderState& state,
    LabShaderValues& values,
    EngineGuideWindow& guideWindow)
{
    // 엔진에 정한 바이어스에 곱하는 배수입니다. 1이면 엔진 그대로입니다.
    ImGui::SetNextItemWidth(150.0f);
    ImGui::SliderFloat("Depth Bias x", &values.shadowDepthBiasScale, 0.0f, 4.0f, "%.2f");
    GuideHelpButton::DrawAtRight(guideWindow, "feature-lab-shadow-bias");
    ImGui::SetNextItemWidth(150.0f);
    ImGui::SliderFloat("Normal Bias x", &values.shadowNormalBiasScale, 0.0f, 4.0f, "%.2f");

    // 빛과 나란한 면일수록 깊이를 더 뒤로 미는 PSO의 래스터라이저 설정입니다.
    ImGui::Checkbox("Slope-scaled bias", &state.slopeScaledShadowBias);
    ImGui::TextDisabled("All at 0: striped shadow acne.");
}
