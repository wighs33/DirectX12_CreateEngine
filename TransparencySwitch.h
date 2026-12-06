#pragma once

class EngineGuideWindow;
struct LabRenderState;

// 반투명한 판 세 장을 세우고, 그리는 순서와 깊이 기록을 바꿔 봅니다.
// 알파 섞기는 이미 칠한 뒤의 색 위에 앞의 색을 덮는 계산이라 먼 것부터 그려야 맞고, 깊이를 남기면 뒤의 판이 지워집니다.
// 이 스위치로 확인하는 질문 : 반투명 물체는 왜 정렬해서 그리나요? 순서와 상관없는 투명(OIT)이란 무엇인가요?
class TransparencySwitch final
{
public:
    TransparencySwitch() = delete;

    static void Draw(LabRenderState& state, EngineGuideWindow& guideWindow);
};
