#include "MsaaSwitch.h"

#include "D3D12Config.h"
#include "GuideHelpButton.h"
#include "LabValues.h"

#include "imgui.h"

#include <cstdio>

void MsaaSwitch::Initialize(ID3D12Device* device)
{
    supportedCounts_ = { 1 };
    for (const UINT sampleCount : { 2u, 4u, 8u })
    {
        // sRGB로 저장하는 RTV, 그대로 저장하는 RTV, 깊이 버퍼가 모두 이 표본 수를 지원해야 합니다.
        if (IsSupported(device, D3D12Config::SceneTargetFormat, sampleCount) &&
            IsSupported(device, D3D12Config::SceneLinearTargetFormat, sampleCount) &&
            IsSupported(device, D3D12Config::DepthFormat, sampleCount))
        {
            supportedCounts_.push_back(sampleCount);
        }
    }
}

void MsaaSwitch::Draw(LabRenderState& state, EngineGuideWindow& guideWindow) const
{
    // 글자를 옆의 동그라미 버튼과 같은 높이에 맞춥니다.
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("MSAA");
    for (const UINT sampleCount : supportedCounts_)
    {
        char label[8];
        std::snprintf(label, sizeof(label), "%ux", sampleCount);
        ImGui::SameLine();
        if (ImGui::RadioButton(label, state.sampleCount == sampleCount))
        {
            // 다음 Frame 전에 D3D12Context가 GPU를 기다렸다가 색과 깊이 Texture를 다시 만듭니다.
            state.sampleCount = sampleCount;
        }
    }
    GuideHelpButton::DrawAtRight(guideWindow, "feature-lab-msaa");
    ImGui::TextDisabled("1x: stair steps on every edge.");
}

const std::vector<UINT>& MsaaSwitch::GetSupportedCounts() const
{
    return supportedCounts_;
}

bool MsaaSwitch::IsSupported(
    ID3D12Device* device,
    DXGI_FORMAT format,
    UINT sampleCount)
{
    D3D12_FEATURE_DATA_MULTISAMPLE_QUALITY_LEVELS levels{};
    levels.Format = format;
    levels.SampleCount = sampleCount;
    levels.Flags = D3D12_MULTISAMPLE_QUALITY_LEVELS_FLAG_NONE;
    return device != nullptr &&
        SUCCEEDED(device->CheckFeatureSupport(
            D3D12_FEATURE_MULTISAMPLE_QUALITY_LEVELS,
            &levels,
            sizeof(levels))) &&
        levels.NumQualityLevels > 0;
}
