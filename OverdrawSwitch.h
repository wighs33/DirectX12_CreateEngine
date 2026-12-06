#pragma once

class EngineGuideWindow;
struct LabRenderState;

// 한 픽셀을 몇 번 칠했는지를 밝기로 봅니다. 칠할 때마다 같은 색을 더하므로 여러 번 칠한 곳일수록 밝습니다.
// 불투명한 것을 앞에서부터 그리면 뒤의 것이 깊이 비교에서 일찍 버려져 덜 칠합니다.
// 이 스위치로 확인하는 질문 : 오버드로우란 무엇인가요? 불투명한 물체를 앞에서부터 정렬해 그리는 이유와 Early-Z는?
class OverdrawSwitch final
{
public:
    OverdrawSwitch() = delete;

    static void Draw(LabRenderState& state, EngineGuideWindow& guideWindow);
};
