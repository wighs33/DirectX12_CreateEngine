#include "PsoWarmupSwitch.h"

#include "GuideHelpButton.h"
#include "LabValues.h"

#include "imgui.h"

void PsoWarmupSwitch::Draw(
    LabRequests& requests,
    const LabReadings& readings,
    EngineGuideWindow& guideWindow)
{
    ImGui::Text("PSOs in cache: %zu", readings.pipelineCount);
    GuideHelpButton::DrawAtRight(guideWindow, "feature-lab-pso-warmup");
    ImGui::Text("Last PSO build: %.2f ms", readings.lastPipelineMilliseconds);

    // 두 요청 모두 D3D12Context가 다음 Frame 전에 GPU를 기다린 뒤 처리합니다.
    if (ImGui::SmallButton("Clear Cache"))
    {
        requests.clearPipelines = true;
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("Prebuild All"))
    {
        requests.prebuildPipelines = true;
    }
    if (readings.prebuildMilliseconds > 0.0f)
    {
        ImGui::Text("Prebuild took %.0f ms", readings.prebuildMilliseconds);
    }
}
