#include "TextureFilterSwitch.h"

#include "GuideHelpButton.h"
#include "LabValues.h"

#include "imgui.h"

namespace
{
    // Shader의 textureFilter 번호와 같은 순서입니다. Sampler는 Root Signature에 미리 넣어 두었습니다.
    const char* const FilterNames[] =
    {
        "Point",
        "Bilinear",
        "Trilinear",
        "Anisotropic 16x"
    };
}

void TextureFilterSwitch::Draw(LabShaderValues& values, EngineGuideWindow& guideWindow)
{
    int filter = static_cast<int>(values.textureFilter);
    ImGui::SetNextItemWidth(150.0f);
    if (ImGui::Combo("Filter", &filter, FilterNames, IM_ARRAYSIZE(FilterNames)))
    {
        values.textureFilter = static_cast<UINT>(filter);
    }
    GuideHelpButton::DrawAtRight(guideWindow, "feature-lab-texture-filter");
    ImGui::TextDisabled("Look at the far floor at a low angle.");
}
