#pragma once

class EngineGuideWindow;
struct LabReadings;
struct LabRenderState;

// 같은 큐브를 수천 개 그리며, 그리기 명령 하나로 모두 그리는 인스턴싱과 큐브마다 명령을 하나씩 기록하는 방법을 견줍니다.
// 명령마다 CPU가 기록하고 GPU가 상태를 확인하므로, 같은 양을 그려도 명령이 많을수록 느려집니다.
// 이 스위치로 확인하는 질문 : 드로우 콜은 왜 비싼가요? 인스턴싱은 무엇을 줄이나요?
class InstancingSwitch final
{
public:
    InstancingSwitch() = delete;

    static void Draw(
        LabRenderState& state,
        const LabReadings& readings,
        EngineGuideWindow& guideWindow);
};
