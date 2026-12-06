#pragma once

class EngineGuideWindow;
struct LabReadings;
struct LabRequests;

// PSO를 처음 쓸 때 만들면 그 Frame이 멈칫하고, 미리 다 만들어 두면 시작이 느려집니다.
// 켜고 끄는 설정이 하나 늘 때마다 만들 수 있는 PSO의 수가 곱으로 늘어납니다.
// 이 스위치로 확인하는 질문 : PSO란 무엇인가요? 셰이더 컴파일 끊김은 왜 생기고 어떻게 줄이나요?
class PsoWarmupSwitch final
{
public:
    PsoWarmupSwitch() = delete;

    static void Draw(
        LabRequests& requests,
        const LabReadings& readings,
        EngineGuideWindow& guideWindow);
};
