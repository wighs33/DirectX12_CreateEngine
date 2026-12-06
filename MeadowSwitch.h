#pragma once

class EngineGuideWindow;
struct LabReadings;
struct LabRenderState;

// 코드로 그린 초원 배경을 켜고 끄며, 먼 곳의 깊이 범위를 따로 잡는 것을 끕니다.
// 끄면 엔진의 Far 평면(100m) 너머가 잘려 하늘만 남습니다.
// 엔진의 Far를 늘리면 near(0.1m)에 정밀도가 몰려 2km에서 깊이 한 칸이 약 2.4m입니다. 먼 패스는 near가 90m라 약 3mm입니다.
// 이 스위치로 확인하는 질문 : Near와 Far 평면은 깊이 정밀도에 어떤 영향을 주나요? 아주 먼 배경은 어떻게 그리나요?
class MeadowSwitch final
{
public:
    MeadowSwitch() = delete;

    static void Draw(
        LabRenderState& state,
        const LabReadings& readings,
        EngineGuideWindow& guideWindow);
};
