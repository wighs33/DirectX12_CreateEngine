#pragma once

class EngineGuideWindow;
struct LabReadings;
struct LabRenderState;
struct LabRequests;

// 여울의 물을 얕은 물 입자(Shallow Water SPH)로 흘리고, 그 방법을 하나씩 바꿔 봅니다.
// 입자는 물기둥 하나이고, 이웃 입자와 겹친 정도로 깊이를 구해 깊은 쪽에서 얕은 쪽으로 밀려 갑니다.
// 이웃 찾기를 칸(Grid)과 모든 쌍(All pairs)으로 바꾸면 같은 물이 몇 배 느려지는지 GPU 시간으로 봅니다.
// 벽 시험은 벽에 부딪혀 되돌아가는 물의 깊이를 이론 값과 견줍니다.
// 이 스위치로 확인하는 질문 : 입자 기반 유체에서 이웃은 어떻게 찾나요? 시뮬레이션이 맞는지는 어떻게 확인하나요?
class FluidSwitch final
{
public:
    FluidSwitch() = delete;

    static void Draw(
        LabRenderState& state,
        LabRequests& requests,
        const LabReadings& readings,
        EngineGuideWindow& guideWindow);
};
