#include "ClipPlaneSwitch.h"

#include "Camera.h"
#include "GuideHelpButton.h"

#include "imgui.h"

#include <algorithm>

void ClipPlaneSwitch::Draw(EngineGuideWindow& guideWindow)
{
    // 값의 자릿수가 크게 달라지므로 로그 눈금으로 움직입니다.
    ImGui::SetNextItemWidth(150.0f);
    ImGui::SliderFloat(
        "Near",
        &nearPlane_,
        0.0001f,
        5.0f,
        "%.4f m",
        ImGuiSliderFlags_Logarithmic);
    GuideHelpButton::DrawAtRight(guideWindow, "feature-lab-clip-plane");

    ImGui::SetNextItemWidth(150.0f);
    ImGui::SliderFloat(
        "Far",
        &farPlane_,
        1.0f,
        10000.0f,
        "%.0f m",
        ImGuiSliderFlags_Logarithmic);

    // 먼 면은 가까운 면보다 멀어야 투영 행렬을 만들 수 있습니다.
    farPlane_ = (std::max)(farPlane_, nearPlane_ + 0.01f);
    // 깊이 정밀도가 모자라면 옷과 살처럼 가까이 겹친 면의 앞뒤가 픽셀마다 뒤바뀝니다.
    ImGui::TextDisabled("Near 0.0001: skin shows through clothes.");
}

void ClipPlaneSwitch::Apply(Camera& camera) const
{
    camera.SetClipPlanes(nearPlane_, farPlane_);
}

void ClipPlaneSwitch::Reset()
{
    *this = ClipPlaneSwitch();
}
