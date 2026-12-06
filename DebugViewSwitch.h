#pragma once

class EngineGuideWindow;
struct LabShaderValues;

// 화면에 최종 색 대신 노멀, UV, 깊이, 그림자 같은 중간 값을 그대로 칠해 봅니다.
// 그림이 이상할 때 어느 단계의 값이 틀렸는지 찾는 방법입니다. 깊이 버퍼 값은 거리에 비례하지 않습니다.
// 이 스위치로 확인하는 질문 : 렌더링 버그는 어떻게 찾나요? 깊이 버퍼 값이 선형이 아닌 이유는 무엇인가요?
class DebugViewSwitch final
{
public:
    DebugViewSwitch() = delete;

    static void Draw(LabShaderValues& values, EngineGuideWindow& guideWindow);
};
