#pragma once

class EngineGuideWindow;
struct LabRenderState;

// 그리지 않고 버릴 면을 고릅니다. 삼각형의 정점이 화면에서 도는 방향으로 앞면과 뒷면을 가립니다.
// 외곽선은 앞면을 지우고 부풀린 뒷면만 남겨 테두리로 씁니다.
// 이 스위치로 확인하는 질문 : 백페이스 컬링은 앞뒤를 어떻게 판단하나요? 뒤집은 껍질 외곽선은 왜 앞면을 지우나요?
class FaceCullSwitch final
{
public:
    FaceCullSwitch() = delete;

    static void Draw(LabRenderState& state, EngineGuideWindow& guideWindow);
};
