#pragma once

#include <d3d12.h>

class Camera;
class EngineGuideWindow;
struct LabRenderState;

// 카메라의 시야(절두체) 밖에 있는 물체를 GPU에 보내기 전에 CPU에서 뺍니다.
// 시야를 고정하고 카메라를 뒤로 빼거나 FOV를 넓히면, 고정한 시야 밖의 물체가 사라지고 시야의 모서리가 선으로 보입니다.
// 이 스위치로 확인하는 질문 : 프러스텀 컬링은 어떻게 하나요? 물체를 감싼 상자와 시야의 여섯 평면을 어떻게 견주나요?
class FrustumCullSwitch final
{
public:
    FrustumCullSwitch() = delete;

    // 고정을 누른 순간의 카메라 행렬을 저장합니다.
    static void Draw(
        LabRenderState& state,
        const Camera& camera,
        EngineGuideWindow& guideWindow);

    // 고정한 시야의 모서리 열두 개를 지금 카메라로 다시 투영해 화면에 선으로 그립니다.
    static void DrawFrozenView(
        const LabRenderState& state,
        const Camera& camera,
        const D3D12_VIEWPORT& viewport);
};
