#pragma once

class EngineGuideWindow;
struct LabRenderState;

// 깊이 테스트를 끄고 켭니다.
// 켜면 픽셀마다 이미 칠한 것보다 카메라에 가까울 때만 칠하고, 끄면 나중에 그린 것이 앞의 것을 덮습니다.
// 이 스위치로 확인하는 질문 : 깊이 버퍼는 무엇을 해결하나요? 그리는 순서와 상관없이 앞뒤가 맞는 이유는 무엇인가요?
class DepthTestSwitch final
{
public:
    DepthTestSwitch() = delete;

    static void Draw(LabRenderState& state, EngineGuideWindow& guideWindow);
};
