#include "MipmapSwitch.h"

#include "BoundingBox.h"
#include "GameObject.h"
#include "GuideHelpButton.h"
#include "LabValues.h"
#include "ResourceManager.h"
#include "Scene.h"

#include "imgui.h"

#include <algorithm>
#include <utility>

namespace
{
    // 장면의 바닥과 깊이가 겹쳐 깜빡이지 않도록 가장 낮은 물체보다 조금 아래에 깝니다.
    constexpr float CheckerFloorGap = 0.01f;
}

void MipmapSwitch::Draw(
    LabShaderValues& values,
    Scene& scene,
    ResourceManager& resourceManager,
    EngineGuideWindow& guideWindow)
{
    // Shader의 mipmapMode : 0은 가장 큰 그림만, 1은 밉맵, 2는 고른 단계를 색으로 보여 줍니다.
    int mode = static_cast<int>(values.mipmapMode);
    ImGui::RadioButton("Off", &mode, 0);
    ImGui::SameLine();
    ImGui::RadioButton("On", &mode, 1);
    ImGui::SameLine();
    ImGui::RadioButton("Show levels", &mode, 2);
    values.mipmapMode = static_cast<UINT>(mode);
    GuideHelpButton::DrawAtRight(guideWindow, "feature-lab-mipmap");

    if (ImGui::SmallButton("Add Checker Floor"))
    {
        AddCheckerFloor(scene, resourceManager);
    }
    ImGui::TextDisabled("The full chain costs about 1/3 more.");
}

void MipmapSwitch::AddCheckerFloor(Scene& scene, ResourceManager& resourceManager)
{
    const Model* const model = resourceManager.FindModel("CheckerFloor");
    if (model == nullptr)
    {
        return;
    }

    // 장면이 비어 있으면 원점 높이에 깝니다.
    float lowest = 0.0f;
    bool hasObject = false;
    for (const GameObject& gameObject : scene.GetGameObjects())
    {
        if (gameObject.GetModel() == nullptr)
        {
            continue;
        }
        const float bottom = gameObject.GetWorldBounds().minimum.y;
        lowest = hasObject ? (std::min)(lowest, bottom) : bottom;
        hasObject = true;
    }

    GameObject floor(model);
    floor.SetName(scene.CreateUniqueName("Checker Floor"));
    floor.GetTransform().SetPosition(0.0f, lowest - CheckerFloorGap, 0.0f);
    scene.AddGameObject(std::move(floor));
}
