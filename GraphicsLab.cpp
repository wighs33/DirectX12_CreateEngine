#include "GraphicsLab.h"

#include "Camera.h"
#include "DebugViewSwitch.h"
#include "DepthTestSwitch.h"
#include "EditorLayout.h"
#include "FaceCullSwitch.h"
#include "FluidSwitch.h"
#include "FrustumCullSwitch.h"
#include "GpuTimingSwitch.h"
#include "GuideHelpButton.h"
#include "InstancingSwitch.h"
#include "LightingModelSwitch.h"
#include "MeadowSwitch.h"
#include "MipmapSwitch.h"
#include "OutlineNormalSwitch.h"
#include "OverdrawSwitch.h"
#include "PsoWarmupSwitch.h"
#include "ShadowBiasSwitch.h"
#include "ShadowMapSwitch.h"
#include "SrgbSwitch.h"
#include "TextureFilterSwitch.h"
#include "TransformOrderSwitch.h"
#include "TransparencySwitch.h"

#include "imgui.h"

namespace
{
    // 스위치 사이를 띄웁니다.
    void DrawGap()
    {
        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();
    }
}

void GraphicsLab::Initialize(ID3D12Device* device)
{
    msaa_.Initialize(device);
}

void GraphicsLab::Draw(
    EngineGuideWindow& guideWindow,
    const LabReadings& readings,
    Scene& scene,
    ResourceManager& resourceManager,
    const Camera& camera,
    const D3D12_VIEWPORT& viewport)
{
    FrustumCullSwitch::DrawFrozenView(renderState_, camera, viewport);
    if (!isOpen_)
    {
        return;
    }

    // 처음 열 때만 자리를 정합니다. 그 뒤로는 사용자가 옮긴 자리를 지킵니다.
    const EditorLayout::Rect rect = EditorLayout::GetLabWindow();
    ImGui::SetNextWindowPos(rect.position, ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(rect.size, ImGuiCond_FirstUseEver);
    // 아래 패널의 글자가 비쳐 섞이지 않도록 바탕을 불투명하게 칠합니다.
    ImGui::SetNextWindowBgAlpha(1.0f);
    if (ImGui::Begin(
            "Graphics Lab",
            &isOpen_,
            ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings))
    {
        if (ImGui::SmallButton("Reset All"))
        {
            Reset();
        }
        GuideHelpButton::DrawAtRight(guideWindow, "feature-lab");
        DrawSwitches(guideWindow, readings, scene, resourceManager, camera);
    }
    ImGui::End();
}

void GraphicsLab::Toggle()
{
    isOpen_ = !isOpen_;
}

bool GraphicsLab::IsOpen() const
{
    return isOpen_;
}

void GraphicsLab::ApplyToCamera(Camera& camera) const
{
    projection_.Apply(camera);
    clipPlanes_.Apply(camera);
}

const LabRenderState& GraphicsLab::GetRenderState() const
{
    return renderState_;
}

const LabShaderValues& GraphicsLab::GetShaderValues() const
{
    return shaderValues_;
}

LabRequests GraphicsLab::TakeRequests()
{
    const LabRequests requests = requests_;
    requests_ = LabRequests();
    return requests;
}

const std::vector<UINT>& GraphicsLab::GetSupportedSampleCounts() const
{
    return msaa_.GetSupportedCounts();
}

void GraphicsLab::Reset()
{
    renderState_ = LabRenderState();
    shaderValues_ = LabShaderValues();
    projection_.Reset();
    clipPlanes_.Reset();
}

void GraphicsLab::DrawSwitches(
    EngineGuideWindow& guideWindow,
    const LabReadings& readings,
    Scene& scene,
    ResourceManager& resourceManager,
    const Camera& camera)
{
    // 비슷한 개념끼리 묶었습니다. 묶음마다 접을 수 있습니다.
    if (ImGui::CollapsingHeader("Depth & Culling", ImGuiTreeNodeFlags_DefaultOpen))
    {
        DepthTestSwitch::Draw(renderState_, guideWindow);
        DrawGap();
        FaceCullSwitch::Draw(renderState_, guideWindow);
        DrawGap();
        FrustumCullSwitch::Draw(renderState_, camera, guideWindow);
    }
    if (ImGui::CollapsingHeader("Camera & Matrices"))
    {
        projection_.Draw(guideWindow);
        DrawGap();
        clipPlanes_.Draw(guideWindow);
        DrawGap();
        TransformOrderSwitch::Draw(renderState_, guideWindow);
    }
    if (ImGui::CollapsingHeader("Anti-aliasing & Shadows"))
    {
        msaa_.Draw(renderState_, guideWindow);
        DrawGap();
        ShadowMapSwitch::Draw(renderState_, shaderValues_, readings, guideWindow);
        DrawGap();
        ShadowBiasSwitch::Draw(renderState_, shaderValues_, guideWindow);
    }
    if (ImGui::CollapsingHeader("Shading"))
    {
        LightingModelSwitch::Draw(shaderValues_, guideWindow);
        DrawGap();
        OutlineNormalSwitch::Draw(shaderValues_, guideWindow);
        DrawGap();
        DebugViewSwitch::Draw(shaderValues_, guideWindow);
    }
    if (ImGui::CollapsingHeader("Textures"))
    {
        MipmapSwitch::Draw(shaderValues_, scene, resourceManager, guideWindow);
        DrawGap();
        TextureFilterSwitch::Draw(shaderValues_, guideWindow);
        DrawGap();
        SrgbSwitch::Draw(renderState_, guideWindow);
    }
    if (ImGui::CollapsingHeader("Performance"))
    {
        InstancingSwitch::Draw(renderState_, readings, guideWindow);
        DrawGap();
        OverdrawSwitch::Draw(renderState_, guideWindow);
        DrawGap();
        GpuTimingSwitch::Draw(shaderValues_, readings, guideWindow);
        DrawGap();
        PsoWarmupSwitch::Draw(requests_, readings, guideWindow);
    }
    if (ImGui::CollapsingHeader("Blending"))
    {
        TransparencySwitch::Draw(renderState_, guideWindow);
    }
    if (ImGui::CollapsingHeader("Background"))
    {
        MeadowSwitch::Draw(renderState_, readings, guideWindow);
    }
    if (ImGui::CollapsingHeader("Simulation"))
    {
        FluidSwitch::Draw(renderState_, requests_, readings, guideWindow);
    }
}
