#include "TransparencySwitch.h"

#include "GuideHelpButton.h"
#include "LabValues.h"

#include "imgui.h"

void TransparencySwitch::Draw(LabRenderState& state, EngineGuideWindow& guideWindow)
{
    ImGui::Checkbox("Glass panes", &state.showGlass);
    GuideHelpButton::DrawAtRight(guideWindow, "feature-lab-transparency");
    ImGui::Checkbox("Sort back to front", &state.sortGlass);
    ImGui::Checkbox("Write depth", &state.glassDepthWrite);
    ImGui::TextDisabled("Unsorted + depth write hides panes.");
}
