#include "GpuTimingSwitch.h"

#include "GuideHelpButton.h"
#include "LabValues.h"

#include "imgui.h"

void GpuTimingSwitch::Draw(
    LabShaderValues& values,
    const LabReadings& readings,
    EngineGuideWindow& guideWindow)
{
    ImGui::Text("GPU frame %.3f ms", readings.gpuTotalMilliseconds);
    GuideHelpButton::DrawAtRight(guideWindow, "feature-lab-gpu-timing");

    // 구간은 GpuTimer가 시각을 찍은 자리 사이입니다.
    for (const GpuTimeSection& section : readings.gpuSections)
    {
        ImGui::BulletText("%-12s %7.3f ms", section.name, section.milliseconds);
    }

    // 장면과 큐브 밭의 Pixel Shader가 픽셀마다 이 값의 32배만큼 계산을 되풀이합니다.
    int pixelCost = static_cast<int>(values.pixelCost);
    ImGui::SetNextItemWidth(150.0f);
    if (ImGui::SliderInt("Pixel Cost", &pixelCost, 0, 64))
    {
        values.pixelCost = static_cast<UINT>(pixelCost);
    }
}
