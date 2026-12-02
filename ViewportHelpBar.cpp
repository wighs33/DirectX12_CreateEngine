#include "ViewportHelpBar.h"

#include "EditorLayout.h"
#include "EngineGuideWindow.h"
#include "GraphicsLab.h"
#include "GuideHelpButton.h"

#include "imgui.h"

void ViewportHelpBar::Draw(EngineGuideWindow& guideWindow, GraphicsLab& lab)
{
    EditorLayout::BeginPanelWithoutTitle(
        "Viewport Help",
        EditorLayout::GetViewportHelpBar());
    DrawItem("Look (RMB)", "feature-camera", guideWindow);
    DrawItem("Pick (LMB)", "feature-picking", guideWindow);
    DrawItem("Stats", "feature-stats", guideWindow);
    DrawItem("Toon", "feature-toon", guideWindow);
    DrawItem("Shadow", "feature-shadow", guideWindow);
    DrawItem("Outline", "feature-outline", guideWindow);
    DrawItem("MSAA", "feature-msaa", guideWindow);

    // 실험실 창을 열고 닫습니다. 열려 있으면 버튼을 밝게 칠합니다.
    const bool isLabOpen = lab.IsOpen();
    if (isLabOpen)
    {
        ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
    }
    if (ImGui::SmallButton("Lab"))
    {
        lab.Toggle();
    }
    if (isLabOpen)
    {
        ImGui::PopStyleColor();
    }
    GuideHelpButton::Draw(guideWindow, "feature-lab");
    ImGui::SameLine();

    if (ImGui::SmallButton("Guide"))
    {
        guideWindow.OpenHome();
    }
    ImGui::End();
}

void ViewportHelpBar::DrawItem(
    const char* label,
    const char* guideId,
    EngineGuideWindow& guideWindow)
{
    ImGui::TextUnformatted(label);
    GuideHelpButton::Draw(guideWindow, guideId);
    ImGui::SameLine();
}
