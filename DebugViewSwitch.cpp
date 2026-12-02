#include "DebugViewSwitch.h"

#include "GuideHelpButton.h"
#include "LabValues.h"

#include "imgui.h"

namespace
{
    // Shader의 debugView 번호와 같은 순서입니다.
    const char* const ViewNames[] =
    {
        "Off",
        "Normal",
        "UV",
        "Depth buffer",
        "Linear depth",
        "Shadow"
    };
}

void DebugViewSwitch::Draw(LabShaderValues& values, EngineGuideWindow& guideWindow)
{
    int view = static_cast<int>(values.debugView);
    ImGui::SetNextItemWidth(150.0f);
    if (ImGui::Combo("Debug View", &view, ViewNames, IM_ARRAYSIZE(ViewNames)))
    {
        values.debugView = static_cast<UINT>(view);
    }
    GuideHelpButton::DrawAtRight(guideWindow, "feature-lab-debug-view");
    ImGui::TextDisabled("Depth buffer is almost white everywhere.");
}
