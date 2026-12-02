#include "ShadowMapSwitch.h"

#include "GuideHelpButton.h"
#include "LabValues.h"

#include "imgui.h"

#include <cstdio>
#include <iterator>

namespace
{
    constexpr UINT Resolutions[] = { 256, 512, 1024, 2048, 4096 };
    constexpr float PreviewSize = 150.0f;
}

void ShadowMapSwitch::Draw(
    LabRenderState& state,
    LabShaderValues& values,
    const LabReadings& readings,
    EngineGuideWindow& guideWindow)
{
    char preview[16];
    std::snprintf(preview, sizeof(preview), "%u", state.shadowResolution);
    ImGui::SetNextItemWidth(110.0f);
    if (ImGui::BeginCombo("Shadow Map", preview))
    {
        for (const UINT resolution : Resolutions)
        {
            char label[16];
            std::snprintf(label, sizeof(label), "%u", resolution);
            if (ImGui::Selectable(label, state.shadowResolution == resolution))
            {
                // 다음 Frame 전에 D3D12Context가 GPU를 기다렸다가 그림자 맵을 새 크기로 만듭니다.
                state.shadowResolution = resolution;
            }
        }
        ImGui::EndCombo();
    }
    GuideHelpButton::DrawAtRight(guideWindow, "feature-lab-shadow-map");

    bool isPcfEnabled = values.shadowFilter != 0;
    if (ImGui::Checkbox("PCF (16 taps)", &isPcfEnabled))
    {
        values.shadowFilter = isPcfEnabled ? 1u : 0u;
    }

    // 깊이를 흑백으로 그립니다. 빛에서 멀수록 밝습니다.
    if (readings.shadowMapPreview != 0)
    {
        ImGui::Image(
            ImTextureRef(static_cast<ImTextureID>(readings.shadowMapPreview)),
            ImVec2(PreviewSize, PreviewSize));
    }
    ImGui::TextDisabled("Light view depth. Brighter = farther.");
}
