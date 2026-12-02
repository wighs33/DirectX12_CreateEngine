#include "ProjectionSwitch.h"

#include "Camera.h"
#include "GuideHelpButton.h"

#include "imgui.h"

void ProjectionSwitch::Draw(EngineGuideWindow& guideWindow)
{
    int mode = isOrthographic_ ? 1 : 0;
    ImGui::RadioButton("Perspective", &mode, 0);
    ImGui::SameLine();
    ImGui::RadioButton("Orthographic", &mode, 1);
    isOrthographic_ = mode == 1;
    GuideHelpButton::DrawAtRight(guideWindow, "feature-lab-projection");

    ImGui::SetNextItemWidth(150.0f);
    if (isOrthographic_)
    {
        ImGui::SliderFloat("View Height", &orthographicHeight_, 0.5f, 40.0f, "%.1f m");
    }
    else
    {
        ImGui::SliderFloat("FOV", &fieldOfViewDegrees_, 10.0f, 120.0f, "%.0f deg");
    }
}

void ProjectionSwitch::Apply(Camera& camera) const
{
    if (isOrthographic_)
    {
        camera.SetOrthographic(orthographicHeight_);
    }
    else
    {
        camera.SetPerspective(fieldOfViewDegrees_);
    }
}

void ProjectionSwitch::Reset()
{
    *this = ProjectionSwitch();
}
