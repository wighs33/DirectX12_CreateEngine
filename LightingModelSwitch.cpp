#include "LightingModelSwitch.h"

#include "GuideHelpButton.h"
#include "LabValues.h"

#include "imgui.h"

namespace
{
    // Shader의 lightingModel 번호와 같은 순서입니다.
    const char* const ModelNames[] =
    {
        "Toon (engine)",
        "Lambert",
        "Half Lambert",
        "Blinn-Phong"
    };
    constexpr UINT BlinnPhong = 3;
}

void LightingModelSwitch::Draw(LabShaderValues& values, EngineGuideWindow& guideWindow)
{
    int model = static_cast<int>(values.lightingModel);
    ImGui::SetNextItemWidth(150.0f);
    if (ImGui::Combo("Lighting", &model, ModelNames, IM_ARRAYSIZE(ModelNames)))
    {
        values.lightingModel = static_cast<UINT>(model);
    }
    GuideHelpButton::DrawAtRight(guideWindow, "feature-lab-lighting-model");

    // 지수가 클수록 반사광이 작고 날카로워집니다.
    if (values.lightingModel == BlinnPhong)
    {
        ImGui::SetNextItemWidth(150.0f);
        ImGui::SliderFloat(
            "Shininess",
            &values.specularPower,
            2.0f,
            256.0f,
            "%.0f",
            ImGuiSliderFlags_Logarithmic);
    }
}
